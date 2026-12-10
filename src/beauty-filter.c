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
#include <obs-hotkey.h>
#include <util/threading.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef BEAUTY_VERSION
#define BEAUTY_VERSION "dev"
#endif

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

bool beauty_ensure_resources(struct beauty_filter *filter, uint32_t width, uint32_t height,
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
