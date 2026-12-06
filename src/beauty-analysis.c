/*
 * OBS Beauty Filter - analysis readbacks
 *
 * Skin/face analysis, exposure measurement and the Face Assist readback path.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-filter-internal.h"

#include <graphics/vec2.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

static void beauty_update_auto_face(struct beauty_filter *filter, const uint8_t *data,
				    uint32_t linesize)
{
	struct beauty_face_region region;

	/* Face assist owns the box while it has a lock: its landmarks are more
	 * accurate than the skin-mask component heuristic.  When the detector
	 * misses too many updates, this function takes over again. */
	if (filter->face_assist && filter->detector && filter->landmark_valid)
		return;

	region = beauty_face_region_detect(data, linesize, filter->analysis_width,
					   filter->analysis_height, 64);

	if (region.valid) {
		if (filter->auto_face_valid) {
			const float blend = 0.35f;
			filter->auto_face.center_x +=
				(region.center_x - filter->auto_face.center_x) * blend;
			filter->auto_face.center_y +=
				(region.center_y - filter->auto_face.center_y) * blend;
			filter->auto_face.half_w +=
				(region.half_w - filter->auto_face.half_w) * blend;
			filter->auto_face.half_h +=
				(region.half_h - filter->auto_face.half_h) * blend;
			filter->auto_face.valid = true;
		} else {
			filter->auto_face = region;
		}
		filter->auto_face_valid = true;
		filter->face_miss_updates = 0;
	} else if (filter->auto_face_valid) {
		if (++filter->face_miss_updates > FACE_HOLD_UPDATES) {
			filter->auto_face_valid = false;
			filter->face_miss_updates = 0;
		}
	}
}

/*
 * Derive the exposure gain from the tiny analysis readback.  b = linear luma,
 * r = raw skin mask.  When skin covers a sensible part of the frame the face
 * dominates the measurement, so a bright window behind the subject does not
 * darken the skin.
 */
struct beauty_analysis_measurement {
	double count;
	double frame_mean;
	double skin_mean;
	double skin_coverage;
};

/* One pass over the <=64x64 readback supplies both the exposure control and
 * the tuning readout.  Keeping the arithmetic here means the numbers shown in
 * the UI are the same ones the shader feedback uses. */
static void beauty_measure_analysis(struct beauty_filter *filter, const uint8_t *pixels,
				    uint32_t linesize, struct beauty_analysis_measurement *out)
{
	double sum = 0.0;
	double skin_sum = 0.0;
	double skin_weight = 0.0;
	uint32_t x, y;

	memset(out, 0, sizeof(*out));

	for (y = 0; y < filter->analysis_height; y++) {
		const uint8_t *row = pixels + (size_t)y * linesize;

		for (x = 0; x < filter->analysis_width; x++) {
			const uint8_t *px = row + (size_t)x * 4;
			const double luma = (double)px[2] / 255.0;
			const double skin = (double)px[0] / 255.0;

			sum += luma;
			skin_sum += luma * skin;
			skin_weight += skin;
		}
	}

	out->count = (double)filter->analysis_width * (double)filter->analysis_height;
	if (out->count < 1.0)
		return;

	out->frame_mean = sum / out->count;
	out->skin_coverage = skin_weight / out->count;
	out->skin_mean = skin_weight > 0.0 ? skin_sum / skin_weight : 0.0;
}

static void beauty_update_light_balance(struct beauty_filter *filter,
					const struct beauty_analysis_measurement *measurement)
{
	const float rate = 0.25f;
	double mean;
	double target;
	double gain;

	if (!measurement || measurement->count < 1.0)
		return;

	mean = measurement->frame_mean;
	target = 0.18;
	if (measurement->skin_coverage > 0.02 && measurement->skin_coverage < 0.90) {
		/* When skin is a meaningful part of the frame the face sets the
		 * exposure, so a bright window behind the subject cannot darken
		 * it.  Skin sits above middle grey in a well-exposed portrait,
		 * hence the higher target for this branch. */
		mean = measurement->skin_mean * 0.85 + measurement->frame_mean * 0.15;
		target = 0.30;
	}

	if (getenv("BEAUTY_DEBUG_LIGHT"))
		(void)fprintf(stderr,
			      "[light] frame=%.3f skin=%.3f cov=%.1f%% mean=%.3f "
			      "target=%.2f gain=%.3f\n",
			      measurement->frame_mean, measurement->skin_mean,
			      100.0 * measurement->skin_coverage, mean, target,
			      target / (mean > 0.004 ? mean : 0.004));

	gain = target / (mean > 0.004 ? mean : 0.004);
	if (gain < 0.50)
		gain = 0.50;
	if (gain > 2.50)
		gain = 2.50;

	if (!filter->auto_gain_valid) {
		filter->auto_gain = (float)gain;
		filter->auto_gain_valid = true;
	} else {
		/* Converge quickly after a real lighting change (walking into a
		 * dark room, a lamp switching off) but keep small corrections
		 * slow so the image does not breathe. */
		double diff = gain - filter->auto_gain;
		double step = rate + 0.45 * (fabs(diff) > 0.75 ? 1.0 : 0.0);
		double blend = step > 1.0 ? 1.0 : step;

		filter->auto_gain += (float)(diff * blend);
	}
}

void beauty_consume_analysis(struct beauty_filter *filter)
{
	uint8_t *pixels = NULL;
	uint32_t linesize = 0;
	struct beauty_analysis_measurement measurement;

	if (!filter->analysis_stage || !filter->analysis_stage_pending)
		return;

	/* Clear the flag first: a failed map must not retry the same copy
	 * forever, and the next analysis tick stages a fresh one anyway. */
	filter->analysis_stage_pending = false;
	if (!gs_stagesurface_map(filter->analysis_stage, &pixels, &linesize))
		return;

	beauty_measure_analysis(filter, pixels, linesize, &measurement);
	if (measurement.count >= 1.0) {
		filter->stats_valid = true;
		filter->stats_skin_coverage = (float)measurement.skin_coverage;
		filter->stats_frame_luma = (float)measurement.frame_mean;
	}

	if (filter->face_aware && !filter->face_manual)
		beauty_update_auto_face(filter, pixels, linesize);
	if (filter->light_balance > 0.0001f)
		beauty_update_light_balance(filter, &measurement);
	gs_stagesurface_unmap(filter->analysis_stage);
}

void beauty_analyse_mask(struct beauty_filter *filter, gs_texture_t *mask_tex)
{
	struct vec2 analysis_texel;

	if (!mask_tex || !filter->analysis_texrender || !filter->analysis_stage)
		return;

	vec2_set(&analysis_texel, 1.0f / (float)filter->analysis_width,
		 1.0f / (float)filter->analysis_height);

	if (filter->p_mask_tex)
		gs_effect_set_texture(filter->p_mask_tex, mask_tex);
	if (filter->p_analysis_texel)
		gs_effect_set_vec2(filter->p_analysis_texel, &analysis_texel);

	const bool previous_fb = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(false);

	gs_texrender_reset(filter->analysis_texrender);
	if (!gs_texrender_begin(filter->analysis_texrender, filter->analysis_width,
				filter->analysis_height)) {
		gs_enable_framebuffer_srgb(previous_fb);
		return;
	}

	gs_ortho(0.0f, (float)filter->analysis_width, 0.0f, (float)filter->analysis_height, -100.0f,
		 100.0f);
	beauty_draw_technique(filter, "MaskAnalysis", filter->analysis_width,
			      filter->analysis_height, mask_tex);
	gs_texrender_end(filter->analysis_texrender);

	/* Queue the copy only.  beauty_consume_analysis() maps it on the next
	 * rendered frame, when the GPU has had a frame to finish the copy, so
	 * the CPU does not stall inside the render pass. */
	gs_stage_texture(filter->analysis_stage,
			 gs_texrender_get_texture(filter->analysis_texrender));
	filter->analysis_stage_pending = true;

	gs_enable_framebuffer_srgb(previous_fb);
}

static void beauty_apply_landmarks(struct beauty_filter *filter)
{
	const float blend = 0.45f;
	struct beauty_face_landmarks *lm = &filter->landmarks;

	if (!lm->valid)
		return;

	if (filter->auto_face_valid) {
		filter->auto_face.center_x += (lm->center_x - filter->auto_face.center_x) * blend;
		filter->auto_face.center_y += (lm->center_y - filter->auto_face.center_y) * blend;
		filter->auto_face.half_w += (lm->half_w - filter->auto_face.half_w) * blend;
		filter->auto_face.half_h += (lm->half_h - filter->auto_face.half_h) * blend;
	} else {
		filter->auto_face.center_x = lm->center_x;
		filter->auto_face.center_y = lm->center_y;
		filter->auto_face.half_w = lm->half_w;
		filter->auto_face.half_h = lm->half_h;
	}
	filter->auto_face.valid = true;
	filter->auto_face_valid = true;
	filter->face_miss_updates = 0;
}

/* Maps the staged detection frame and copies it into the detector queue.  The
 * map happens on the frame after the copy was queued, so it never waits on a
 * GPU that is still finishing the current frame. */
void beauty_consume_detect(struct beauty_filter *filter)
{
	uint8_t *pixels = NULL;
	uint32_t linesize = 0;
	struct beauty_face_landmarks detected;

	if (!filter->detector || !filter->detect_stage)
		return;

	if (filter->detect_stage_pending) {
		filter->detect_stage_pending = false;
		if (gs_stagesurface_map(filter->detect_stage, &pixels, &linesize)) {
			beauty_face_detector_submit(filter->detector, pixels, filter->detect_width,
						    filter->detect_height, linesize);
			gs_stagesurface_unmap(filter->detect_stage);
		}
	}

	if (!filter->face_assist || !filter->face_aware || filter->face_manual) {
		filter->landmark_valid = false;
		filter->landmark_miss_updates = 0;
		return;
	}

	if (!beauty_face_detector_poll(filter->detector, &detected))
		return;

	if (detected.valid) {
		if (filter->landmark_valid) {
			const float blend = 0.50f;
			struct beauty_face_landmarks *lm = &filter->landmarks;

			lm->center_x += (detected.center_x - lm->center_x) * blend;
			lm->center_y += (detected.center_y - lm->center_y) * blend;
			lm->half_w += (detected.half_w - lm->half_w) * blend;
			lm->half_h += (detected.half_h - lm->half_h) * blend;
			lm->eye_right_x += (detected.eye_right_x - lm->eye_right_x) * blend;
			lm->eye_right_y += (detected.eye_right_y - lm->eye_right_y) * blend;
			lm->eye_left_x += (detected.eye_left_x - lm->eye_left_x) * blend;
			lm->eye_left_y += (detected.eye_left_y - lm->eye_left_y) * blend;
			lm->mouth_x += (detected.mouth_x - lm->mouth_x) * blend;
			lm->mouth_y += (detected.mouth_y - lm->mouth_y) * blend;
			lm->mouth_half_w += (detected.mouth_half_w - lm->mouth_half_w) * blend;
			lm->score = detected.score;
		} else {
			filter->landmarks = detected;
		}
		filter->landmarks.valid = true;
		filter->landmark_valid = true;
		filter->landmark_miss_updates = 0;
		beauty_apply_landmarks(filter);
	} else if (filter->landmark_valid) {
		if (++filter->landmark_miss_updates >= LANDMARK_HOLD_UPDATES) {
			filter->landmark_valid = false;
			filter->landmark_miss_updates = 0;
		}
	}
}

/* Renders a downscaled, display-referred copy of the frame into the detection
 * stage.  The copy is queued here and mapped by beauty_consume_detect(). */
void beauty_analyse_face(struct beauty_filter *filter, gs_texture_t *src_tex, float hdr_scale)
{
	if (!src_tex || !filter->detect_texrender || !filter->detect_stage)
		return;

	/* gs_technique_end() clears every effect uniform each pass, so the
	 * detector copy needs hdr_scale again even though the mask pass set
	 * it earlier in the frame. */
	if (filter->p_hdr_scale)
		gs_effect_set_float(filter->p_hdr_scale, hdr_scale);

	if (filter->p_image) {
		if (gs_is_srgb_format(filter->src_format))
			gs_effect_set_texture_srgb(filter->p_image, src_tex);
		else
			gs_effect_set_texture(filter->p_image, src_tex);
	}

	const bool previous_fb = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(false);
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);

	gs_texrender_reset(filter->detect_texrender);
	if (!gs_texrender_begin(filter->detect_texrender, filter->detect_width,
				filter->detect_height)) {
		gs_blend_state_pop();
		gs_enable_framebuffer_srgb(previous_fb);
		return;
	}

	gs_ortho(0.0f, (float)filter->detect_width, 0.0f, (float)filter->detect_height, -100.0f,
		 100.0f);
	beauty_draw_technique(filter, "DetectCopy", filter->detect_width, filter->detect_height,
			      src_tex);
	gs_texrender_end(filter->detect_texrender);

	gs_stage_texture(filter->detect_stage, gs_texrender_get_texture(filter->detect_texrender));
	filter->detect_stage_pending = true;

	gs_blend_state_pop();
	gs_enable_framebuffer_srgb(previous_fb);
}
