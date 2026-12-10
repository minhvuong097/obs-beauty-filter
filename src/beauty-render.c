/*
 * OBS Beauty Filter - render passes
 *
 * Source capture, skin mask, low-resolution base, main pass and the final
 * draw.  The timing helpers stay next to the passes they measure.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-filter-internal.h"

#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <util/threading.h>

static const char *beauty_technique(enum beauty_quality quality);

static bool beauty_space_is_extended(enum gs_color_space space)
{
	return space == GS_CS_SRGB_16F || space == GS_CS_709_EXTENDED || space == GS_CS_709_SCRGB;
}

/* Face Assist is optional and off by default, so its worker is started on the
 * first rendered frame that needs it.  The render thread owns the pointer, and
 * a backend/CPU that cannot run the detector is remembered so the attempt is
 * not repeated every frame. */
static void beauty_ensure_detector(struct beauty_filter *filter)
{
	if (filter->detector || filter->detector_unavailable)
		return;

	filter->detector = beauty_face_detector_create();
	if (!filter->detector) {
		filter->detector_unavailable = true;
		blog(LOG_INFO, "[obs-beauty-filter] face assist is unavailable on this CPU/build; "
			       "the heuristic face box stays active");
	}
}

/* Per-frame state shared by the render helpers.  It lives on the render
 * thread's stack; nothing here is visible to the properties thread. */
struct beauty_frame {
	uint32_t width;
	uint32_t height;
	enum gs_color_space output_space;
	gs_texture_t *src_tex;
	gs_texture_t *mask_tex;
	struct vec2 texel;
	struct vec2 face_center;
	struct vec2 face_size;
	struct vec4 eye_zones;
	struct vec4 mouth_zone;
	float radius;
	float hdr_scale;
	bool is_hdr;
	bool use_mask_tex;
	bool face_valid;
	bool landmark_render_valid;
	bool previous_linear;
};

/* Captures the upstream source into the render target the beauty passes
 * read.  Returns false when the filter must skip this frame; all skip
 * paths stay before beauty_gpu_timing_begin(). */
static bool beauty_capture_source(struct beauty_filter *filter, struct beauty_frame *frame)
{
	obs_source_t *target;
	obs_source_t *parent;
	uint32_t target_flags;

	target = obs_filter_get_target(filter->context);
	parent = obs_filter_get_parent(filter->context);
	if (!target || !parent)
		return false;

	frame->width = obs_source_get_base_width(target);
	frame->height = obs_source_get_base_height(target);
	if (!frame->width || !frame->height)
		return false;

	const enum gs_color_space preferred_spaces[] = {
		GS_CS_SRGB,
		GS_CS_SRGB_16F,
		GS_CS_709_EXTENDED,
		GS_CS_709_SCRGB,
	};
	const enum gs_color_space source_space =
		obs_source_get_color_space(target, OBS_COUNTOF(preferred_spaces), preferred_spaces);

	if (source_space != GS_CS_SRGB && source_space != GS_CS_SRGB_16F &&
	    source_space != GS_CS_709_EXTENDED && source_space != GS_CS_709_SCRGB)
		return false;

	/* Capture directly into the current output space.  OBS converts the
	 * source (including HDR tonemapping/scaling) while rendering it into
	 * this texrender, so the main pass always writes values in the same
	 * space as the target. */
	frame->output_space = gs_get_color_space();

	if (!beauty_ensure_resources(filter, frame->width, frame->height, frame->output_space))
		return false;

	/* Consume the analysis staged on the previous frame before submitting
	 * new GPU work, so the Map call never waits on a fresh copy. */
	beauty_consume_analysis(filter);
	beauty_consume_detect(filter);

	/* 1. Capture the source into a texture we control. */
	gs_texrender_reset(filter->src_texrender);
	gs_blend_state_push();
	gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE,
				   GS_BLEND_INVSRCALPHA);
	if (gs_texrender_begin_with_color_space(filter->src_texrender, frame->width, frame->height,
						frame->output_space)) {
		struct vec4 clear_color;
		vec4_zero(&clear_color);
		gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);

		gs_ortho(0.0f, (float)frame->width, 0.0f, (float)frame->height, -100.0f, 100.0f);

		target_flags = obs_source_get_output_flags(target);
		if (target == parent && !(target_flags & OBS_SOURCE_CUSTOM_DRAW) &&
		    !(target_flags & OBS_SOURCE_ASYNC))
			obs_source_default_render(target);
		else
			obs_source_video_render(target);

		gs_texrender_end(filter->src_texrender);
	}
	gs_blend_state_pop();

	frame->src_tex = gs_texrender_get_texture(filter->src_texrender);
	return frame->src_tex != NULL;
}

/* Starts the optional diagnostic timer.  The timing state belongs to the
 * render thread, so beauty_update() only leaves a reset request behind. */
static bool beauty_begin_gpu_timing(struct beauty_filter *filter)
{
	/* The optional diagnostic timer starts after the source capture so the
	 * reading describes the beauty passes, not the upstream source.  The
	 * query is read many frames later by beauty_gpu_timing_tick(). */
	if (filter->gpu_timing_enabled && !beauty_gpu_timing_create(&filter->gpu_timing)) {
		if (!filter->gpu_timing_failed_logged) {
			blog(LOG_WARNING,
			     "[obs-beauty-filter] GPU timing is unavailable on this backend; "
			     "the filter keeps rendering normally");
			filter->gpu_timing_failed_logged = true;
		}
	}
	/* beauty_update() only sets a flag; the timing state belongs to this
	 * thread.  Exchange rather than load-then-clear so a settings change
	 * that arrives during this frame is not lost. */
	if (os_atomic_exchange_bool(&filter->gpu_timing_reset_requested, false))
		beauty_gpu_timing_reset(&filter->gpu_timing);
	if (filter->gpu_timing_width != filter->width ||
	    filter->gpu_timing_height != filter->height) {
		beauty_gpu_timing_reset(&filter->gpu_timing);
		filter->gpu_timing_width = filter->width;
		filter->gpu_timing_height = filter->height;
	}
	return beauty_gpu_timing_begin(&filter->gpu_timing, filter->gpu_timing_enabled);
}

/* Binds the captured frame and derives the per-frame scale parameters.  The
 * linear-sRGB state stays active until the final pass restores it. */
static void beauty_prepare_frame(struct beauty_filter *filter, struct beauty_frame *frame)
{
	float radius_scale;

	frame->previous_linear = gs_set_linear_srgb(true);
	if (filter->p_image) {
		if (gs_is_srgb_format(filter->src_format))
			gs_effect_set_texture_srgb(filter->p_image, frame->src_tex);
		else
			gs_effect_set_texture(filter->p_image, frame->src_tex);
	}

	vec2_set(&frame->texel, 1.0f / (float)frame->width, 1.0f / (float)frame->height);
	radius_scale = (float)frame->height / 1080.0f;
	if (radius_scale < 0.25f)
		radius_scale = 0.25f;
	frame->radius = filter->radius * radius_scale;

	frame->hdr_scale = 1.0f;
	frame->is_hdr = beauty_space_is_extended(frame->output_space);
	if (frame->output_space == GS_CS_709_SCRGB) {
		float sdr_white = obs_get_video_sdr_white_level();
		if (sdr_white < 1.0f)
			sdr_white = 300.0f;
		frame->hdr_scale = 80.0f / sdr_white;
	}

	/* hdr_scale is needed by the base pass even when the mask is disabled. */
	if (filter->p_hdr_scale)
		gs_effect_set_float(filter->p_hdr_scale, frame->hdr_scale);
}

/* Runs the half-resolution mask pass and resolves the face region used by
 * the main pass.  mask_tex is always assigned, including the fallback to the
 * white texture when the mask is off or the render target failed. */
static void beauty_render_mask_pass(struct beauty_filter *filter, struct beauty_frame *frame)
{
	/* The mask pass also carries the luma used by the light balance, so it
	 * has to run whenever that control is on, even with skin detection
	 * disabled. */
	const bool need_mask = filter->skin_detect || filter->face_aware ||
			       filter->teeth_whiten > 0.0001f || filter->eye_brighten > 0.0001f ||
			       filter->light_balance > 0.0001f;

	/* 2. Skin mask + temporal stabilisation (half resolution). */
	if (need_mask) {
		const bool previous_fb = gs_framebuffer_srgb_enabled();
		gs_texture_t *history_tex = filter->white_tex;
		const int write_index = filter->mask_index;
		bool mask_rendered = false;
		float face_cx = 0.0f;
		float face_cy = 0.0f;
		float face_hw = 0.0f;
		float face_hh = 0.0f;

		if (filter->history_valid)
			history_tex =
				gs_texrender_get_texture(filter->mask_texrender[write_index ^ 1]);
		if (!history_tex)
			history_tex = filter->white_tex;

		if (filter->p_history_tex)
			gs_effect_set_texture(filter->p_history_tex, history_tex);
		if (filter->p_texel_size)
			gs_effect_set_vec2(filter->p_texel_size, &frame->texel);
		if (filter->p_skin_sensitivity)
			gs_effect_set_float(filter->p_skin_sensitivity, filter->skin_sensitivity);
		if (filter->p_temporal_strength)
			gs_effect_set_float(filter->p_temporal_strength, filter->temporal_strength);
		if (filter->p_history_valid)
			gs_effect_set_float(filter->p_history_valid,
					    filter->history_valid ? 1.0f : 0.0f);
		if (filter->p_hdr_scale)
			gs_effect_set_float(filter->p_hdr_scale, frame->hdr_scale);

		frame->face_valid = false;
		if (filter->face_aware) {
			if (filter->face_manual) {
				frame->face_valid = true;
				face_cx = filter->face_cx;
				face_cy = filter->face_cy;
				face_hw = filter->face_w * 0.5f;
				face_hh = filter->face_h * 0.5f;
			} else if (filter->auto_face_valid) {
				frame->face_valid = true;
				face_cx = filter->auto_face.center_x;
				face_cy = filter->auto_face.center_y;
				face_hw = filter->auto_face.half_w;
				face_hh = filter->auto_face.half_h;
			}
		}
		vec2_set(&frame->face_center, face_cx, face_cy);
		vec2_set(&frame->face_size, face_hw, face_hh);
		if (filter->face_aware && !filter->face_manual && filter->landmark_valid &&
		    filter->landmarks.valid) {
			frame->landmark_render_valid = true;
			frame->eye_zones.x = filter->landmarks.eye_right_x;
			frame->eye_zones.y = filter->landmarks.eye_right_y;
			frame->eye_zones.z = filter->landmarks.eye_left_x;
			frame->eye_zones.w = filter->landmarks.eye_left_y;
			frame->mouth_zone.x = filter->landmarks.mouth_x;
			frame->mouth_zone.y = filter->landmarks.mouth_y;
			frame->mouth_zone.z = filter->landmarks.mouth_half_w;
		}
		if (filter->p_face_valid)
			gs_effect_set_float(filter->p_face_valid, frame->face_valid ? 1.0f : 0.0f);
		if (filter->p_face_aware)
			gs_effect_set_float(filter->p_face_aware, filter->face_aware ? 1.0f : 0.0f);
		if (filter->p_face_center)
			gs_effect_set_vec2(filter->p_face_center, &frame->face_center);
		if (filter->p_face_size)
			gs_effect_set_vec2(filter->p_face_size, &frame->face_size);
		if (filter->p_landmark_valid)
			gs_effect_set_float(filter->p_landmark_valid,
					    frame->landmark_render_valid ? 1.0f : 0.0f);
		if (filter->p_eye_zones)
			gs_effect_set_vec4(filter->p_eye_zones, &frame->eye_zones);
		if (filter->p_mouth_zone)
			gs_effect_set_vec4(filter->p_mouth_zone, &frame->mouth_zone);

		const bool mask_timing =
			beauty_gpu_timing_phase_begin(&filter->gpu_timing, BEAUTY_GPU_PHASE_MASK);
		gs_enable_framebuffer_srgb(false);
		gs_blend_state_push();
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);

		gs_texrender_reset(filter->mask_texrender[write_index]);
		if (gs_texrender_begin(filter->mask_texrender[write_index], filter->mask_width,
				       filter->mask_height)) {
			gs_ortho(0.0f, (float)filter->mask_width, 0.0f, (float)filter->mask_height,
				 -100.0f, 100.0f);
			beauty_draw_technique(filter, "MaskPass", filter->mask_width,
					      filter->mask_height, frame->src_tex);
			gs_texrender_end(filter->mask_texrender[write_index]);
			mask_rendered = true;
		}

		gs_blend_state_pop();
		gs_enable_framebuffer_srgb(previous_fb);
		beauty_gpu_timing_phase_end(&filter->gpu_timing, BEAUTY_GPU_PHASE_MASK,
					    mask_timing);

		frame->mask_tex = gs_texrender_get_texture(filter->mask_texrender[write_index]);
		if (mask_rendered && frame->mask_tex) {
			frame->use_mask_tex = true;
			filter->history_valid = true;
			filter->mask_index ^= 1;
		} else {
			frame->mask_tex = filter->white_tex;
			frame->use_mask_tex = false;
		}
	} else {
		frame->mask_tex = filter->white_tex;
		filter->history_valid = false;
	}
}

/* The tiny readback drives the face box and the automatic light balance.  It
 * is <= 64x64 RGBA and never touches a full-resolution frame, so it can run a
 * few times per second on either path. */
static void beauty_run_readbacks(struct beauty_filter *filter, struct beauty_frame *frame)
{
	filter->frame_counter++;
	{
		if (filter->face_aware && filter->face_assist && !filter->face_manual)
			beauty_ensure_detector(filter);

		const bool face_tick = frame->use_mask_tex && filter->face_aware &&
				       !filter->face_manual &&
				       (filter->frame_counter % FACE_READBACK_INTERVAL) == 0;
		const bool light_tick = filter->light_balance > 0.0001f &&
					(filter->frame_counter % LIGHT_READBACK_INTERVAL) == 0;
		const bool stats_tick = (filter->frame_counter % STATS_READBACK_INTERVAL) == 0;
		const bool detect_tick = filter->face_aware && filter->face_assist &&
					 filter->detector && !filter->face_manual &&
					 (filter->frame_counter % DETECT_READBACK_INTERVAL) == 0;

		if (face_tick || light_tick || stats_tick)
			beauty_analyse_mask(filter, frame->mask_tex);
		if (detect_tick)
			beauty_analyse_face(filter, frame->src_tex, frame->hdr_scale);
	}
}

/* 3. Low-resolution bilateral base for frequency separation.  This is
 * skipped when smoothing is off or when the GPU refused the extra render
 * target; the main shader then falls back to a full-resolution bilateral
 * kernel.  base_tex_out is white-bound by the caller when this returns
 * false. */
static bool beauty_render_base_pass(struct beauty_filter *filter, struct beauty_frame *frame,
				    gs_texture_t **base_tex_out)
{
	bool base_rendered = false;
	gs_texture_t *base_tex = NULL;

	if (filter->base_texrender && filter->amount > 0.0001f && frame->radius > 0.01f) {
		struct vec2 base_texel;
		const float base_radius = frame->radius / (float)filter->base_divisor;
		const bool previous_fb = gs_framebuffer_srgb_enabled();

		vec2_set(&base_texel, 1.0f / (float)filter->base_width,
			 1.0f / (float)filter->base_height);

		if (filter->p_texel_size)
			gs_effect_set_vec2(filter->p_texel_size, &base_texel);
		if (filter->p_radius)
			gs_effect_set_float(filter->p_radius, base_radius);
		if (filter->p_detail)
			gs_effect_set_float(filter->p_detail, filter->detail);
		if (filter->p_hdr_scale)
			gs_effect_set_float(filter->p_hdr_scale, frame->hdr_scale);

		if (filter->p_image) {
			if (gs_is_srgb_format(filter->src_format))
				gs_effect_set_texture_srgb(filter->p_image, frame->src_tex);
			else
				gs_effect_set_texture(filter->p_image, frame->src_tex);
		}

		const bool base_timing =
			beauty_gpu_timing_phase_begin(&filter->gpu_timing, BEAUTY_GPU_PHASE_BASE);
		gs_enable_framebuffer_srgb(false);
		gs_blend_state_push();
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);

		gs_texrender_reset(filter->base_texrender);
		if (gs_texrender_begin(filter->base_texrender, filter->base_width,
				       filter->base_height)) {
			gs_ortho(0.0f, (float)filter->base_width, 0.0f, (float)filter->base_height,
				 -100.0f, 100.0f);
			beauty_draw_technique(filter, "BlurBase", filter->base_width,
					      filter->base_height, frame->src_tex);
			gs_texrender_end(filter->base_texrender);

			base_tex = gs_texrender_get_texture(filter->base_texrender);
			base_rendered = base_tex != NULL;
		}

		gs_blend_state_pop();
		gs_enable_framebuffer_srgb(previous_fb);
		beauty_gpu_timing_phase_end(&filter->gpu_timing, BEAUTY_GPU_PHASE_BASE,
					    base_timing);
	}

	*base_tex_out = base_tex;
	return base_rendered;
}

/* 4. Main processing pass.  The setters are split into contiguous ranges,
 * not by topic, because the effect state is global and the order is part of
 * the behaviour. */
static void beauty_bind_main_inputs(struct beauty_filter *filter, struct beauty_frame *frame,
				    bool base_rendered, gs_texture_t *base_tex)
{
	if (filter->p_base_tex)
		gs_effect_set_texture(filter->p_base_tex,
				      base_rendered ? base_tex : filter->white_tex);
	if (filter->p_base_valid)
		gs_effect_set_float(filter->p_base_valid, base_rendered ? 1.0f : 0.0f);

	const bool is_8bit = filter->src_format == GS_RGBA || filter->src_format == GS_BGRA ||
			     filter->src_format == GS_BGRX;
	filter->dither_strength = (filter->anti_banding && is_8bit) ? (1.0f / 255.0f) : 0.0f;
	if (filter->p_dither)
		gs_effect_set_float(filter->p_dither, filter->dither_strength);

	if (filter->p_mask_tex)
		gs_effect_set_texture(filter->p_mask_tex, frame->mask_tex);
	if (filter->p_texel_size)
		gs_effect_set_vec2(filter->p_texel_size, &frame->texel);
	if (filter->p_radius)
		gs_effect_set_float(filter->p_radius, frame->radius);
	if (filter->p_amount)
		gs_effect_set_float(filter->p_amount, filter->amount);
	if (filter->p_detail)
		gs_effect_set_float(filter->p_detail, filter->detail);
	if (filter->p_skin_detect)
		gs_effect_set_float(filter->p_skin_detect, filter->skin_detect ? 1.0f : 0.0f);
	if (filter->p_skin_sensitivity)
		gs_effect_set_float(filter->p_skin_sensitivity, filter->skin_sensitivity);
	if (filter->p_mask_feather)
		gs_effect_set_float(filter->p_mask_feather, filter->mask_feather);
	if (filter->p_mask_contrast)
		gs_effect_set_float(filter->p_mask_contrast, filter->mask_contrast);
}

static void beauty_bind_main_look(struct beauty_filter *filter)
{
	if (filter->p_brightness)
		gs_effect_set_float(filter->p_brightness, filter->brightness);
	if (filter->p_warmth)
		gs_effect_set_float(filter->p_warmth, filter->warmth);
	if (filter->p_saturation)
		gs_effect_set_float(filter->p_saturation, filter->saturation);
	if (filter->p_vibrance)
		gs_effect_set_float(filter->p_vibrance, filter->vibrance);
	if (filter->p_tint)
		gs_effect_set_float(filter->p_tint, filter->tint);
	if (filter->p_contrast)
		gs_effect_set_float(filter->p_contrast, filter->contrast);
	if (filter->p_rosy)
		gs_effect_set_float(filter->p_rosy, filter->rosy);
	if (filter->p_even_tone)
		gs_effect_set_float(filter->p_even_tone, filter->even_tone);
	if (filter->p_clarity)
		gs_effect_set_float(filter->p_clarity, filter->clarity);
	if (filter->p_glow)
		gs_effect_set_float(filter->p_glow, filter->glow);
}

static void beauty_bind_main_zones(struct beauty_filter *filter, struct beauty_frame *frame)
{
	if (filter->p_light_balance)
		gs_effect_set_float(filter->p_light_balance, filter->light_balance);
	if (filter->p_auto_gain)
		gs_effect_set_float(filter->p_auto_gain,
				    filter->auto_gain_valid ? filter->auto_gain : 1.0f);
	if (filter->p_strength)
		gs_effect_set_float(filter->p_strength, filter->strength);
	if (filter->p_opacity)
		gs_effect_set_float(filter->p_opacity, filter->opacity);
	if (filter->p_mask_preview)
		gs_effect_set_float(filter->p_mask_preview, filter->mask_preview ? 1.0f : 0.0f);
	if (filter->p_split_view)
		gs_effect_set_float(filter->p_split_view, filter->split_view ? 1.0f : 0.0f);
	if (filter->p_split_position)
		gs_effect_set_float(filter->p_split_position, filter->split_position);
	if (filter->p_split_axis)
		gs_effect_set_float(filter->p_split_axis,
				    filter->split_axis_horizontal ? 1.0f : 0.0f);
	if (filter->p_split_flip)
		gs_effect_set_float(filter->p_split_flip, filter->split_flip ? 1.0f : 0.0f);
	if (filter->p_use_mask_tex)
		gs_effect_set_float(filter->p_use_mask_tex, frame->use_mask_tex ? 1.0f : 0.0f);
	if (filter->p_face_valid)
		gs_effect_set_float(filter->p_face_valid, frame->face_valid ? 1.0f : 0.0f);
	if (filter->p_face_aware)
		gs_effect_set_float(filter->p_face_aware, filter->face_aware ? 1.0f : 0.0f);
	if (filter->p_face_center)
		gs_effect_set_vec2(filter->p_face_center, &frame->face_center);
	if (filter->p_face_size)
		gs_effect_set_vec2(filter->p_face_size, &frame->face_size);
	if (filter->p_landmark_valid)
		gs_effect_set_float(filter->p_landmark_valid,
				    frame->landmark_render_valid ? 1.0f : 0.0f);
	if (filter->p_eye_zones)
		gs_effect_set_vec4(filter->p_eye_zones, &frame->eye_zones);
	if (filter->p_mouth_zone)
		gs_effect_set_vec4(filter->p_mouth_zone, &frame->mouth_zone);
	if (filter->p_teeth_whiten)
		gs_effect_set_float(filter->p_teeth_whiten, filter->teeth_whiten);
	if (filter->p_eye_brighten)
		gs_effect_set_float(filter->p_eye_brighten, filter->eye_brighten);
	if (filter->p_under_eye)
		gs_effect_set_float(filter->p_under_eye, filter->under_eye);
	if (filter->p_zone_preview)
		gs_effect_set_float(filter->p_zone_preview, filter->zone_preview ? 1.0f : 0.0f);
	if (filter->p_hdr_scale)
		gs_effect_set_float(filter->p_hdr_scale, frame->hdr_scale);
	if (filter->p_is_hdr)
		gs_effect_set_float(filter->p_is_hdr, frame->is_hdr ? 1.0f : 0.0f);
}

static void beauty_draw_final_pass(struct beauty_filter *filter, struct beauty_frame *frame)
{
	bool split_linear;

	/* Rebind the captured frame right before the main pass: switching
	 * techniques resets the texture unit bindings in some backends. */
	if (filter->p_image) {
		if (gs_is_srgb_format(filter->src_format))
			gs_effect_set_texture_srgb(filter->p_image, frame->src_tex);
		else
			gs_effect_set_texture(filter->p_image, frame->src_tex);
	}

	split_linear = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);

	const bool final_timing =
		beauty_gpu_timing_phase_begin(&filter->gpu_timing, BEAUTY_GPU_PHASE_FINAL);
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	beauty_draw_technique(filter, beauty_technique(filter->quality), 0, 0, frame->src_tex);
	gs_blend_state_pop();

	gs_enable_framebuffer_srgb(split_linear);
	gs_set_linear_srgb(frame->previous_linear);
	beauty_gpu_timing_phase_end(&filter->gpu_timing, BEAUTY_GPU_PHASE_FINAL, final_timing);
}

void beauty_render(void *data, gs_effect_t *unused)
{
	struct beauty_filter *filter = data;
	struct beauty_frame frame = {0};
	gs_texture_t *base_tex = NULL;
	bool timing_started;
	bool base_rendered;

	UNUSED_PARAMETER(unused);

	if (!filter->effect) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	if (!beauty_capture_source(filter, &frame)) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	timing_started = beauty_begin_gpu_timing(filter);
	beauty_prepare_frame(filter, &frame);
	beauty_render_mask_pass(filter, &frame);
	beauty_run_readbacks(filter, &frame);
	base_rendered = beauty_render_base_pass(filter, &frame, &base_tex);
	beauty_bind_main_inputs(filter, &frame, base_rendered, base_tex);
	beauty_bind_main_look(filter);
	beauty_bind_main_zones(filter, &frame);
	beauty_draw_final_pass(filter, &frame);

	beauty_gpu_timing_end(&filter->gpu_timing, timing_started);
	beauty_gpu_timing_tick(&filter->gpu_timing);
}

static const char *beauty_technique(enum beauty_quality quality)
{
	switch (quality) {
	case BEAUTY_QUALITY_FAST:
		return "DrawFast";
	case BEAUTY_QUALITY_HIGH:
		return "DrawHigh";
	case BEAUTY_QUALITY_BALANCED:
	default:
		return "DrawBalanced";
	}
}
