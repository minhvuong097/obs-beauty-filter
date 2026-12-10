/*
 * OBS Beauty Filter
 *
 * A GPU beauty filter for livestreams: edge-preserving skin smoothing,
 * temporal mask stabilisation, heuristic face-zone processing (teeth and
 * eyes), skin-weighted complexion adjustments and HDR-safe output.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-custom-presets.h"
#include "beauty-diagnostics.h"
#include "beauty-filter-internal.h"
#include "beauty-filter.h"
#include "beauty-presets.h"
#include "beauty-settings.h"
#include "face-detect.h"
#include "face-region.h"

#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <obs-hotkey.h>
#include <util/threading.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef BEAUTY_VERSION
#define BEAUTY_VERSION "dev"
#endif

static const char *beauty_technique(enum beauty_quality quality);

static const char *beauty_get_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return obs_module_text("BeautyFilter");
}

/* OBS shows this under Settings -> Hotkeys for the filter source.  Toggling
 * the source's enabled state is exactly what the eye icon in the filter list
 * does, so the hotkey and the UI stay in sync. */
static void beauty_toggle_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	struct beauty_filter *filter = data;

	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	if (!pressed || !filter || !filter->context)
		return;

	obs_source_set_enabled(filter->context, !obs_source_enabled(filter->context));
}

/* Momentary bypass for A/B checks.  The previous enabled state is restored on
 * release, so holding the key never changes what the filter list shows after
 * the user lets go. */
static void beauty_compare_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	struct beauty_filter *filter = data;

	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	if (!filter || !filter->context)
		return;

	if (pressed) {
		filter->compare_was_enabled = obs_source_enabled(filter->context);
		obs_source_set_enabled(filter->context, false);
	} else {
		obs_source_set_enabled(filter->context, filter->compare_was_enabled);
	}
}

static float clamp_float(float value, float lo, float hi)
{
	return value < lo ? lo : (value > hi ? hi : value);
}

/* Every value is clamped again on the way in: a hand-edited scene
 * collection, an older preset or a future UI bug must never feed an
 * out-of-range uniform to the shader. */
static float beauty_setting_float(obs_data_t *settings, const char *name, float lo, float hi)
{
	return clamp_float((float)obs_data_get_double(settings, name), lo, hi);
}

static void beauty_update(void *data, obs_data_t *settings)
{
	struct beauty_filter *filter = data;
	const char *quality;

	filter->amount = beauty_setting_float(settings, S_AMOUNT, 0.0f, 1.0f);
	filter->radius = beauty_setting_float(settings, S_RADIUS, 0.0f, 24.0f);
	filter->detail = beauty_setting_float(settings, S_DETAIL, 0.0f, 1.0f);
	filter->skin_sensitivity = beauty_setting_float(settings, S_SKIN_SENSITIVITY, 0.0f, 1.0f);
	filter->mask_feather = beauty_setting_float(settings, S_MASK_FEATHER, 0.0f, 1.0f);
	filter->mask_contrast = beauty_setting_float(settings, S_MASK_CONTRAST, 0.0f, 1.0f);

	filter->brightness = beauty_setting_float(settings, S_BRIGHTNESS, -50.0f, 50.0f) / 100.0f;
	filter->warmth = beauty_setting_float(settings, S_WARMTH, -50.0f, 50.0f) / 100.0f;
	filter->saturation = beauty_setting_float(settings, S_SATURATION, -50.0f, 50.0f) / 100.0f;
	filter->vibrance = beauty_setting_float(settings, S_VIBRANCE, -50.0f, 50.0f) / 100.0f;
	filter->tint = beauty_setting_float(settings, S_TINT, -50.0f, 50.0f) / 100.0f;
	filter->contrast = beauty_setting_float(settings, S_CONTRAST, -50.0f, 50.0f) / 100.0f;
	filter->rosy = beauty_setting_float(settings, S_ROSY, 0.0f, 1.0f);
	filter->even_tone = beauty_setting_float(settings, S_EVEN_TONE, 0.0f, 1.0f);

	filter->clarity = beauty_setting_float(settings, S_CLARITY, 0.0f, 1.0f);
	filter->glow = beauty_setting_float(settings, S_GLOW, 0.0f, 1.0f);
	filter->light_balance = beauty_setting_float(settings, S_LIGHT_BALANCE, 0.0f, 1.0f);
	filter->strength = beauty_setting_float(settings, S_STRENGTH, 0.0f, 1.0f);
	filter->opacity = beauty_setting_float(settings, S_OPACITY, 0.0f, 1.0f);
	filter->split_position = beauty_setting_float(settings, S_SPLIT_POSITION, 0.0f, 1.0f);

	{
		const char *layout = obs_data_get_string(settings, S_SPLIT_LAYOUT);

		filter->split_axis_horizontal =
			layout && (strcmp(layout, "top") == 0 || strcmp(layout, "bottom") == 0);
		filter->split_flip =
			layout && (strcmp(layout, "right") == 0 || strcmp(layout, "bottom") == 0);
	}

	filter->temporal_strength = beauty_setting_float(settings, S_TEMPORAL, 0.0f, 1.0f);
	filter->teeth_whiten = beauty_setting_float(settings, S_TEETH, 0.0f, 1.0f);
	filter->eye_brighten = beauty_setting_float(settings, S_EYES, 0.0f, 1.0f);
	filter->under_eye = beauty_setting_float(settings, S_UNDER_EYE, 0.0f, 1.0f);

	filter->face_cx = beauty_setting_float(settings, S_FACE_CX, 0.0f, 1.0f);
	filter->face_cy = beauty_setting_float(settings, S_FACE_CY, 0.0f, 1.0f);
	filter->face_w = beauty_setting_float(settings, S_FACE_W, 0.02f, 1.0f);
	filter->face_h = beauty_setting_float(settings, S_FACE_H, 0.02f, 1.0f);

	filter->skin_detect = obs_data_get_bool(settings, S_SKIN_DETECT);
	filter->mask_preview = obs_data_get_bool(settings, S_MASK_PREVIEW);
	filter->split_view = obs_data_get_bool(settings, S_SPLIT_VIEW);
	filter->face_aware = obs_data_get_bool(settings, S_FACE_AWARE);
	filter->zone_preview = obs_data_get_bool(settings, S_ZONE_PREVIEW);
	filter->face_assist = obs_data_get_bool(settings, S_FACE_ASSIST);
	filter->face_manual = obs_data_get_bool(settings, S_FACE_MANUAL);
	if (!filter->face_assist || !filter->face_aware) {
		filter->landmark_valid = false;
		filter->landmark_miss_updates = 0;
	}
	filter->anti_banding = obs_data_get_bool(settings, S_ANTI_BANDING);
	filter->gpu_timing_enabled = obs_data_get_bool(settings, S_GPU_TIMING);
	/* Any settings change can alter the GPU cost, so the render thread
	 * restarts the measurement instead of averaging two configurations. */
	os_atomic_set_bool(&filter->gpu_timing_reset_requested, true);

	quality = obs_data_get_string(settings, S_QUALITY);
	if (quality && strcmp(quality, "fast") == 0)
		filter->quality = BEAUTY_QUALITY_FAST;
	else if (quality && strcmp(quality, "high") == 0)
		filter->quality = BEAUTY_QUALITY_HIGH;
	else
		filter->quality = BEAUTY_QUALITY_BALANCED;

	/* Do not carry an old exposure measurement into a fresh enable. */
	if (filter->light_balance <= 0.0001f) {
		filter->auto_gain = 1.0f;
		filter->auto_gain_valid = false;
	}
}

static void beauty_release_resources(struct beauty_filter *filter)
{
	gs_texrender_destroy(filter->src_texrender);
	gs_texrender_destroy(filter->mask_texrender[0]);
	gs_texrender_destroy(filter->mask_texrender[1]);
	gs_texrender_destroy(filter->analysis_texrender);
	gs_texrender_destroy(filter->base_texrender);
	gs_stagesurface_destroy(filter->analysis_stage);
	gs_texrender_destroy(filter->detect_texrender);
	gs_stagesurface_destroy(filter->detect_stage);
	gs_texture_destroy(filter->white_tex);
	beauty_gpu_timing_destroy(&filter->gpu_timing);

	filter->src_texrender = NULL;
	filter->mask_texrender[0] = NULL;
	filter->mask_texrender[1] = NULL;
	filter->analysis_texrender = NULL;
	filter->base_texrender = NULL;
	filter->analysis_stage = NULL;
	filter->analysis_stage_pending = false;
	filter->detect_texrender = NULL;
	filter->detect_stage = NULL;
	filter->detect_stage_pending = false;
	filter->detect_width = 0;
	filter->detect_height = 0;
	filter->white_tex = NULL;
	filter->base_width = 0;
	filter->base_height = 0;
	filter->base_divisor = 0;
	filter->dither_strength = 0.0f;
	filter->resources_ready = false;
	filter->history_valid = false;
	filter->mask_index = 0;
	filter->frame_counter = 0;
	filter->auto_face_valid = false;
	filter->face_miss_updates = 0;
	filter->landmark_valid = false;
	filter->landmark_miss_updates = 0;
	memset(&filter->landmarks, 0, sizeof(filter->landmarks));
	memset(&filter->auto_face, 0, sizeof(filter->auto_face));
}

static bool beauty_space_is_extended(enum gs_color_space space)
{
	return space == GS_CS_SRGB_16F || space == GS_CS_709_EXTENDED || space == GS_CS_709_SCRGB;
}

static bool beauty_ensure_resources(struct beauty_filter *filter, uint32_t width, uint32_t height,
				    enum gs_color_space space)
{
	static const uint8_t white_pixel[4] = {255, 255, 255, 255};
	const uint8_t *white_ptr = white_pixel;
	/* The base holds linear light.  Keep it in half float even for SDR:
	 * quantising a blurred linear image to 8 bits creates visible steps in
	 * skin shadows before the final sRGB encode. */
	const enum gs_color_format base_format = GS_RGBA16F;

	if (filter->resources_ready && filter->width == width && filter->height == height &&
	    filter->space == space && filter->quality_at_alloc == filter->quality)
		return true;

	beauty_release_resources(filter);

	filter->width = width;
	filter->height = height;
	filter->space = space;
	filter->src_format = gs_get_format_from_space(space);
	filter->mask_width = (width + 1) / 2;
	filter->mask_height = (height + 1) / 2;
	filter->quality_at_alloc = filter->quality;

	/* The bilateral base is rendered at a fraction of the output
	 * resolution.  Smaller bases are cheaper and allow a wider blur with a
	 * fixed 25-tap kernel; the full-resolution detail is reconstructed in
	 * the final pass. */
	switch (filter->quality) {
	case BEAUTY_QUALITY_FAST:
		filter->base_divisor = 4;
		break;
	case BEAUTY_QUALITY_HIGH:
		filter->base_divisor = 2;
		break;
	case BEAUTY_QUALITY_BALANCED:
	default:
		filter->base_divisor = 3;
		break;
	}

	{
		uint32_t max_divisor = width / 32;
		if (height / 32 < max_divisor)
			max_divisor = height / 32;
		if (max_divisor < 1)
			max_divisor = 1;
		if (filter->base_divisor > max_divisor)
			filter->base_divisor = max_divisor;
		if (filter->base_divisor > 8)
			filter->base_divisor = 8;
		if (filter->base_divisor < 1)
			filter->base_divisor = 1;
	}

	filter->base_width = (width + filter->base_divisor - 1) / filter->base_divisor;
	filter->base_height = (height + filter->base_divisor - 1) / filter->base_divisor;
	if (filter->base_width < 1)
		filter->base_width = 1;
	if (filter->base_height < 1)
		filter->base_height = 1;

	filter->analysis_width = FACE_GRID_WIDTH;
	filter->analysis_height =
		(uint32_t)lround((double)FACE_GRID_WIDTH * (double)height / (double)width);
	if (filter->analysis_height < 16)
		filter->analysis_height = 16;
	if (filter->analysis_height > FACE_GRID_MAX_HEIGHT)
		filter->analysis_height = FACE_GRID_MAX_HEIGHT;

	{
		uint32_t longest = width > height ? width : height;
		double scale =
			longest > DETECT_MAX_SIZE ? (double)DETECT_MAX_SIZE / (double)longest : 1.0;
		filter->detect_width = (uint32_t)lround((double)width * scale);
		filter->detect_height = (uint32_t)lround((double)height * scale);
		if (filter->detect_width < 2)
			filter->detect_width = 2;
		if (filter->detect_height < 2)
			filter->detect_height = 2;
	}

	filter->src_texrender = gs_texrender_create(filter->src_format, GS_ZS_NONE);
	filter->mask_texrender[0] = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	filter->mask_texrender[1] = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	filter->analysis_texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	filter->base_texrender = gs_texrender_create(base_format, GS_ZS_NONE);
	filter->analysis_stage =
		gs_stagesurface_create(filter->analysis_width, filter->analysis_height, GS_RGBA);
	filter->detect_texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	filter->detect_stage =
		gs_stagesurface_create(filter->detect_width, filter->detect_height, GS_RGBA);
	filter->white_tex = gs_texture_create(1, 1, GS_RGBA, 1, &white_ptr, 0);

	if (!filter->src_texrender || !filter->mask_texrender[0] || !filter->mask_texrender[1] ||
	    !filter->analysis_texrender || !filter->base_texrender || !filter->analysis_stage ||
	    !filter->detect_texrender || !filter->detect_stage || !filter->white_tex) {
		if (!filter->resource_failed) {
			blog(LOG_ERROR,
			     "[obs-beauty-filter] Failed to allocate GPU resources for %ux%u; "
			     "passing the source through",
			     width, height);
			filter->resource_failed = true;
		}
		beauty_release_resources(filter);
		return false;
	}

	filter->resources_ready = true;
	filter->resource_failed = false;
	return true;
}

void beauty_draw_technique(struct beauty_filter *filter, const char *name, uint32_t width,
			   uint32_t height, gs_texture_t *draw_tex)
{
	gs_technique_t *tech = gs_effect_get_technique(filter->effect, name);
	size_t passes;
	size_t i;

	if (!tech)
		return;

	passes = gs_technique_begin(tech);
	for (i = 0; i < passes; ++i) {
		gs_technique_begin_pass(tech, i);
		gs_draw_sprite(draw_tex, 0, width, height);
		gs_technique_end_pass(tech);
	}
	gs_technique_end(tech);
}

/* A changed shader or a rename in the C code otherwise fails silently: the
 * render passes still run, but a control stops working.  Log the exact
 * uniforms that are missing once, at creation. */
static void beauty_check_effect_params(struct beauty_filter *filter)
{
	const struct {
		const char *name;
		gs_eparam_t *param;
	} required[] = {
		{"image", filter->p_image},
		{"mask_tex", filter->p_mask_tex},
		{"history_tex", filter->p_history_tex},
		{"base_tex", filter->p_base_tex},
		{"texel_size", filter->p_texel_size},
		{"analysis_texel", filter->p_analysis_texel},
		{"radius", filter->p_radius},
		{"amount", filter->p_amount},
		{"detail", filter->p_detail},
		{"skin_detect", filter->p_skin_detect},
		{"skin_sensitivity", filter->p_skin_sensitivity},
		{"mask_feather", filter->p_mask_feather},
		{"mask_contrast", filter->p_mask_contrast},
		{"brightness", filter->p_brightness},
		{"warmth", filter->p_warmth},
		{"saturation", filter->p_saturation},
		{"vibrance", filter->p_vibrance},
		{"tint", filter->p_tint},
		{"contrast", filter->p_contrast},
		{"rosy", filter->p_rosy},
		{"even_tone", filter->p_even_tone},
		{"clarity", filter->p_clarity},
		{"glow", filter->p_glow},
		{"light_balance", filter->p_light_balance},
		{"auto_gain", filter->p_auto_gain},
		{"strength", filter->p_strength},
		{"opacity", filter->p_opacity},
		{"mask_preview", filter->p_mask_preview},
		{"split_view", filter->p_split_view},
		{"split_position", filter->p_split_position},
		{"split_axis", filter->p_split_axis},
		{"split_flip", filter->p_split_flip},
		{"temporal_strength", filter->p_temporal_strength},
		{"history_valid", filter->p_history_valid},
		{"use_mask_tex", filter->p_use_mask_tex},
		{"face_aware", filter->p_face_aware},
		{"face_valid", filter->p_face_valid},
		{"face_center", filter->p_face_center},
		{"face_size", filter->p_face_size},
		{"landmark_valid", filter->p_landmark_valid},
		{"eye_zones", filter->p_eye_zones},
		{"mouth_zone", filter->p_mouth_zone},
		{"teeth_whiten", filter->p_teeth_whiten},
		{"eye_brighten", filter->p_eye_brighten},
		{"under_eye", filter->p_under_eye},
		{"zone_preview", filter->p_zone_preview},
		{"hdr_scale", filter->p_hdr_scale},
		{"is_hdr", filter->p_is_hdr},
		{"base_valid", filter->p_base_valid},
		{"dither_strength", filter->p_dither},
	};
	size_t missing = 0;
	size_t i;

	for (i = 0; i < OBS_COUNTOF(required); i++) {
		if (required[i].param)
			continue;

		blog(LOG_WARNING,
		     "[obs-beauty-filter] effect is missing uniform '%s'; "
		     "the related control will not work",
		     required[i].name);
		missing++;
	}

	if (missing)
		blog(LOG_ERROR,
		     "[obs-beauty-filter] %zu required effect uniform(s) missing; "
		     "the installed beauty_filter.effect does not match this build",
		     missing);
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

static void beauty_render(void *data, gs_effect_t *unused)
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

/* Returns the position of the active preset in the built-in list followed by
 * the custom list.  A manually tuned "custom" selection has no position. */
static bool beauty_current_preset_index(obs_data_t *settings, size_t *index)
{
	const char *id = obs_data_get_string(settings, S_PRESET);
	size_t i;

	if (!id)
		return false;

	if (beauty_preset_is_custom_id(id)) {
		size_t custom_index;

		if (!beauty_custom_preset_index_of(beauty_preset_custom_name(id), &custom_index))
			return false;

		*index = beauty_preset_count() + custom_index;
		return true;
	}

	for (i = 0; i < beauty_preset_count(); i++) {
		const struct beauty_preset *preset = beauty_preset_at(i);

		if (preset && preset->id && strcmp(preset->id, id) == 0) {
			*index = i;
			return true;
		}
	}

	return false;
}

/* Applies the next or previous entry in the same order as the preset menu.
 * From a manually tuned "custom" selection, Next starts at the first preset
 * and Previous starts at the last one. */
static bool beauty_cycle_preset(struct beauty_filter *filter, bool forward)
{
	obs_data_t *settings;
	size_t builtin;
	size_t total;
	size_t index;
	char label[160];

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	builtin = beauty_preset_count();
	total = builtin + beauty_custom_preset_count();
	if (total == 0) {
		obs_data_release(settings);
		return false;
	}

	if (!beauty_current_preset_index(settings, &index))
		index = forward ? total - 1 : 0;

	index = forward ? (index + 1) % total : (index + total - 1) % total;

	if (index < builtin) {
		const struct beauty_preset *preset = beauty_preset_at(index);
		char key[64];

		if (!preset) {
			obs_data_release(settings);
			return false;
		}

		beauty_preset_apply(settings, preset);
		obs_data_set_string(settings, S_PRESET, preset->id);
		obs_data_set_string(settings, S_PRESET_NAME, "");
		(void)snprintf(key, sizeof(key), "Preset.%s", preset->id);
		(void)snprintf(label, sizeof(label), "%s", obs_module_text(key));
	} else {
		char name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
		char id[sizeof(BEAUTY_CUSTOM_PREFIX) + BEAUTY_CUSTOM_PRESET_MAX_NAME];

		if (!beauty_custom_preset_name_at(index - builtin, name, sizeof(name)) ||
		    !beauty_custom_preset_apply(settings, name)) {
			obs_data_release(settings);
			return false;
		}

		(void)snprintf(id, sizeof(id), "%s%s", BEAUTY_CUSTOM_PREFIX, name);
		obs_data_set_string(settings, S_PRESET, id);
		obs_data_set_string(settings, S_PRESET_NAME, name);
		(void)snprintf(label, sizeof(label), T_PRESET_CUSTOM_ENTRY, name);
	}

	(void)snprintf(filter->preset_status, sizeof(filter->preset_status), T_PRESET_STATUS_CYCLED,
		       label);
	obs_source_update(filter->context, settings);
	obs_data_release(settings);
	return true;
}

static void beauty_next_preset_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey,
				      bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	if (pressed)
		beauty_cycle_preset(data, true);
}

static void beauty_previous_preset_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey,
					  bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	if (pressed)
		beauty_cycle_preset(data, false);
}

static void beauty_defaults(obs_data_t *settings)
{
	obs_data_set_default_string(settings, S_PRESET, "custom");
	obs_data_set_default_string(settings, S_PRESET_NAME, "");
	obs_data_set_default_bool(settings, S_PRESET_IMPORT_REPLACE, false);
	obs_data_set_default_double(settings, S_AMOUNT, 0.35);
	obs_data_set_default_double(settings, S_RADIUS, 6.0);
	obs_data_set_default_double(settings, S_DETAIL, 0.35);
	obs_data_set_default_bool(settings, S_SKIN_DETECT, true);
	obs_data_set_default_double(settings, S_SKIN_SENSITIVITY, 0.50);
	obs_data_set_default_double(settings, S_MASK_FEATHER, 0.0);
	obs_data_set_default_double(settings, S_MASK_CONTRAST, 0.0);
	obs_data_set_default_bool(settings, S_MASK_PREVIEW, false);

	obs_data_set_default_double(settings, S_BRIGHTNESS, 0.0);
	obs_data_set_default_double(settings, S_WARMTH, 0.0);
	obs_data_set_default_double(settings, S_SATURATION, 0.0);
	obs_data_set_default_double(settings, S_VIBRANCE, 12.0);
	obs_data_set_default_double(settings, S_TINT, 0.0);
	obs_data_set_default_double(settings, S_CONTRAST, 6.0);
	obs_data_set_default_double(settings, S_ROSY, 0.15);

	obs_data_set_default_double(settings, S_CLARITY, 0.10);
	obs_data_set_default_double(settings, S_GLOW, 0.05);
	obs_data_set_default_double(settings, S_LIGHT_BALANCE, 0.35);
	obs_data_set_default_double(settings, S_EVEN_TONE, 0.0);

	obs_data_set_default_bool(settings, S_FACE_AWARE, true);
	obs_data_set_default_bool(settings, S_FACE_ASSIST, false);
	obs_data_set_default_double(settings, S_TEMPORAL, 0.60);
	obs_data_set_default_double(settings, S_TEETH, 0.0);
	obs_data_set_default_double(settings, S_EYES, 0.0);
	obs_data_set_default_double(settings, S_UNDER_EYE, 0.0);
	obs_data_set_default_bool(settings, S_ZONE_PREVIEW, false);
	obs_data_set_default_bool(settings, S_FACE_MANUAL, false);
	obs_data_set_default_double(settings, S_FACE_CX, 0.50);
	obs_data_set_default_double(settings, S_FACE_CY, 0.45);
	obs_data_set_default_double(settings, S_FACE_W, 0.32);
	obs_data_set_default_double(settings, S_FACE_H, 0.42);

	obs_data_set_default_string(settings, S_QUALITY, "balanced");
	obs_data_set_default_double(settings, S_STRENGTH, 1.0);
	obs_data_set_default_bool(settings, S_SPLIT_VIEW, false);
	obs_data_set_default_double(settings, S_SPLIT_POSITION, 0.5);
	obs_data_set_default_string(settings, S_SPLIT_LAYOUT, "left");
	obs_data_set_default_double(settings, S_OPACITY, 1.0);
	obs_data_set_default_bool(settings, S_ANTI_BANDING, true);
	obs_data_set_default_bool(settings, S_GPU_TIMING, false);
}

static void beauty_register_hotkeys(struct beauty_filter *filter)
{
	obs_source_t *context = filter->context;

	filter->toggle_hotkey = obs_hotkey_register_source(
		context, "obs-beauty-filter.toggle", T_HOTKEY_TOGGLE, beauty_toggle_hotkey, filter);
	filter->next_preset_hotkey =
		obs_hotkey_register_source(context, "obs-beauty-filter.next-preset",
					   T_HOTKEY_NEXT_PRESET, beauty_next_preset_hotkey, filter);
	filter->previous_preset_hotkey = obs_hotkey_register_source(
		context, "obs-beauty-filter.previous-preset", T_HOTKEY_PREVIOUS_PRESET,
		beauty_previous_preset_hotkey, filter);
	filter->compare_hotkey =
		obs_hotkey_register_source(context, "obs-beauty-filter.compare", T_HOTKEY_COMPARE,
					   beauty_compare_hotkey, filter);
}

static void *beauty_create(obs_data_t *settings, obs_source_t *context)
{
	struct beauty_filter *filter = bzalloc(sizeof(*filter));
	char *effect_path = obs_module_file("beauty_filter.effect");

	filter->context = context;
	filter->toggle_hotkey = OBS_INVALID_HOTKEY_ID;
	filter->next_preset_hotkey = OBS_INVALID_HOTKEY_ID;
	filter->previous_preset_hotkey = OBS_INVALID_HOTKEY_ID;
	filter->compare_hotkey = OBS_INVALID_HOTKEY_ID;

	if (!effect_path) {
		blog(LOG_ERROR, "[obs-beauty-filter] Could not find 'beauty_filter.effect'. "
				"Check that the module data directory is installed correctly.");
		bfree(filter);
		return NULL;
	}

	obs_enter_graphics();
	filter->effect = gs_effect_create_from_file(effect_path, NULL);
	filter->effect_failed = !filter->effect;
	if (filter->effect) {
		filter->p_image = gs_effect_get_param_by_name(filter->effect, "image");
		filter->p_mask_tex = gs_effect_get_param_by_name(filter->effect, "mask_tex");
		filter->p_history_tex = gs_effect_get_param_by_name(filter->effect, "history_tex");
		filter->p_base_tex = gs_effect_get_param_by_name(filter->effect, "base_tex");
		filter->p_base_valid = gs_effect_get_param_by_name(filter->effect, "base_valid");
		filter->p_dither = gs_effect_get_param_by_name(filter->effect, "dither_strength");
		filter->p_texel_size = gs_effect_get_param_by_name(filter->effect, "texel_size");
		filter->p_analysis_texel =
			gs_effect_get_param_by_name(filter->effect, "analysis_texel");
		filter->p_radius = gs_effect_get_param_by_name(filter->effect, "radius");
		filter->p_amount = gs_effect_get_param_by_name(filter->effect, "amount");
		filter->p_detail = gs_effect_get_param_by_name(filter->effect, "detail");
		filter->p_skin_detect = gs_effect_get_param_by_name(filter->effect, "skin_detect");
		filter->p_skin_sensitivity =
			gs_effect_get_param_by_name(filter->effect, "skin_sensitivity");
		filter->p_mask_feather =
			gs_effect_get_param_by_name(filter->effect, "mask_feather");
		filter->p_mask_contrast =
			gs_effect_get_param_by_name(filter->effect, "mask_contrast");
		filter->p_brightness = gs_effect_get_param_by_name(filter->effect, "brightness");
		filter->p_warmth = gs_effect_get_param_by_name(filter->effect, "warmth");
		filter->p_saturation = gs_effect_get_param_by_name(filter->effect, "saturation");
		filter->p_vibrance = gs_effect_get_param_by_name(filter->effect, "vibrance");
		filter->p_tint = gs_effect_get_param_by_name(filter->effect, "tint");
		filter->p_contrast = gs_effect_get_param_by_name(filter->effect, "contrast");
		filter->p_rosy = gs_effect_get_param_by_name(filter->effect, "rosy");
		filter->p_even_tone = gs_effect_get_param_by_name(filter->effect, "even_tone");
		filter->p_clarity = gs_effect_get_param_by_name(filter->effect, "clarity");
		filter->p_glow = gs_effect_get_param_by_name(filter->effect, "glow");
		filter->p_light_balance =
			gs_effect_get_param_by_name(filter->effect, "light_balance");
		filter->p_auto_gain = gs_effect_get_param_by_name(filter->effect, "auto_gain");
		filter->p_strength = gs_effect_get_param_by_name(filter->effect, "strength");
		filter->p_opacity = gs_effect_get_param_by_name(filter->effect, "opacity");
		filter->p_mask_preview =
			gs_effect_get_param_by_name(filter->effect, "mask_preview");
		filter->p_split_view = gs_effect_get_param_by_name(filter->effect, "split_view");
		filter->p_split_position =
			gs_effect_get_param_by_name(filter->effect, "split_position");
		filter->p_split_axis = gs_effect_get_param_by_name(filter->effect, "split_axis");
		filter->p_split_flip = gs_effect_get_param_by_name(filter->effect, "split_flip");
		filter->p_temporal_strength =
			gs_effect_get_param_by_name(filter->effect, "temporal_strength");
		filter->p_history_valid =
			gs_effect_get_param_by_name(filter->effect, "history_valid");
		filter->p_use_mask_tex =
			gs_effect_get_param_by_name(filter->effect, "use_mask_tex");
		filter->p_face_aware = gs_effect_get_param_by_name(filter->effect, "face_aware");
		filter->p_face_valid = gs_effect_get_param_by_name(filter->effect, "face_valid");
		filter->p_face_center = gs_effect_get_param_by_name(filter->effect, "face_center");
		filter->p_face_size = gs_effect_get_param_by_name(filter->effect, "face_size");
		filter->p_landmark_valid =
			gs_effect_get_param_by_name(filter->effect, "landmark_valid");
		filter->p_eye_zones = gs_effect_get_param_by_name(filter->effect, "eye_zones");
		filter->p_mouth_zone = gs_effect_get_param_by_name(filter->effect, "mouth_zone");
		filter->p_teeth_whiten =
			gs_effect_get_param_by_name(filter->effect, "teeth_whiten");
		filter->p_eye_brighten =
			gs_effect_get_param_by_name(filter->effect, "eye_brighten");
		filter->p_under_eye = gs_effect_get_param_by_name(filter->effect, "under_eye");
		filter->p_zone_preview =
			gs_effect_get_param_by_name(filter->effect, "zone_preview");
		filter->p_hdr_scale = gs_effect_get_param_by_name(filter->effect, "hdr_scale");
		filter->p_is_hdr = gs_effect_get_param_by_name(filter->effect, "is_hdr");
		beauty_check_effect_params(filter);
	}
	obs_leave_graphics();

	if (!filter->effect) {
		blog(LOG_WARNING, "[obs-beauty-filter] Failed to load '%s'", effect_path);
		bfree(effect_path);
		bfree(filter);
		return NULL;
	}

	bfree(effect_path);

	/* Face Assist's worker is created lazily on the first rendered frame
	 * that needs it, so a filter with Face Assist off holds no idle thread. */

	beauty_register_hotkeys(filter);
	beauty_update(filter, settings);
	return filter;
}

static void beauty_destroy(void *data)
{
	struct beauty_filter *filter = data;

	if (filter->toggle_hotkey != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(filter->toggle_hotkey);
	if (filter->next_preset_hotkey != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(filter->next_preset_hotkey);
	if (filter->previous_preset_hotkey != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(filter->previous_preset_hotkey);
	if (filter->compare_hotkey != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(filter->compare_hotkey);

	obs_enter_graphics();
	beauty_release_resources(filter);
	gs_effect_destroy(filter->effect);
	obs_leave_graphics();

	beauty_face_detector_destroy(filter->detector);
	bfree(filter);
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

static enum gs_color_space beauty_get_color_space(void *data, size_t count,
						  const enum gs_color_space *preferred_spaces)
{
	struct beauty_filter *filter = data;
	const enum gs_color_space potential_spaces[] = {
		GS_CS_SRGB,
		GS_CS_SRGB_16F,
		GS_CS_709_EXTENDED,
		GS_CS_709_SCRGB,
	};
	obs_source_t *target = obs_filter_get_target(filter->context);
	const enum gs_color_space source_space =
		target ? obs_source_get_color_space(target, OBS_COUNTOF(potential_spaces),
						    potential_spaces)
		       : GS_CS_SRGB;

	UNUSED_PARAMETER(count);
	UNUSED_PARAMETER(preferred_spaces);

	return source_space;
}

struct obs_source_info beauty_filter_info = {
	.id = "beauty_filter",
	.type = OBS_SOURCE_TYPE_FILTER,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_SRGB,
	.get_name = beauty_get_name,
	.create = beauty_create,
	.destroy = beauty_destroy,
	.update = beauty_update,
	.video_render = beauty_render,
	.get_properties = beauty_properties,
	.get_defaults = beauty_defaults,
	.video_get_color_space = beauty_get_color_space,
};
