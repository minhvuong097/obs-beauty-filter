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
#include "beauty-filter.h"
#include "beauty-presets.h"
#include "beauty-settings.h"
#include "face-detect.h"
#include "face-region.h"

#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <obs-hotkey.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef BEAUTY_VERSION
#define BEAUTY_VERSION "dev"
#endif

/* clang-format off */

#define T_HDR_INFO              obs_module_text("HdrInfo")

#define T_PRESET                obs_module_text("Preset")
#define T_PRESET_CUSTOM         obs_module_text("Preset.custom")
#define T_PRESET_NAME           obs_module_text("Preset.Name")
#define T_PRESET_SAVE           obs_module_text("Preset.Save")
#define T_PRESET_DELETE         obs_module_text("Preset.Delete")
#define T_PRESET_RESET          obs_module_text("Preset.Reset")
#define T_PRESET_CUSTOM_ENTRY   obs_module_text("Preset.CustomEntry")
#define T_PRESET_STATUS_SAVED   obs_module_text("Preset.StatusSaved")
#define T_PRESET_STATUS_DELETED obs_module_text("Preset.StatusDeleted")
#define T_PRESET_STATUS_BAD     obs_module_text("Preset.StatusBadName")
#define T_PRESET_STATUS_WRITE   obs_module_text("Preset.StatusWriteFailed")
#define T_PRESET_STATUS_MISSING obs_module_text("Preset.StatusNotFound")
#define T_PRESET_STATUS_RESET   obs_module_text("Preset.StatusReset")

/* Preset files and hotkey */
#define T_GROUP_PRESET_FILES           obs_module_text("Group.PresetFiles")
#define T_PRESET_EXPORT                obs_module_text("Preset.Export")
#define T_PRESET_IMPORT                obs_module_text("Preset.Import")
#define T_PRESET_EXPORT_PATH           obs_module_text("Preset.ExportPath")
#define T_PRESET_IMPORT_PATH           obs_module_text("Preset.ImportPath")
#define T_PRESET_STATUS_EXPORTED       obs_module_text("Preset.StatusExported")
#define T_PRESET_STATUS_EXPORT_EMPTY   obs_module_text("Preset.StatusExportEmpty")
#define T_PRESET_STATUS_IMPORTED       obs_module_text("Preset.StatusImported")
#define T_PRESET_STATUS_IMPORT_SKIPPED obs_module_text("Preset.StatusImportSkipped")
#define T_PRESET_STATUS_IMPORT_EMPTY   obs_module_text("Preset.StatusImportEmpty")
#define T_PRESET_STATUS_PATH_MISSING   obs_module_text("Preset.StatusPathMissing")
#define T_PRESET_STATUS_CYCLED         obs_module_text("Preset.StatusCycled")
#define T_PRESET_RENAME                obs_module_text("Preset.Rename")
#define T_PRESET_DUPLICATE             obs_module_text("Preset.Duplicate")
#define T_PRESET_SORT                  obs_module_text("Preset.Sort")
#define T_PRESET_STATUS_RENAMED        obs_module_text("Preset.StatusRenamed")
#define T_PRESET_STATUS_DUPLICATED     obs_module_text("Preset.StatusDuplicated")
#define T_PRESET_STATUS_SORTED         obs_module_text("Preset.StatusSorted")
#define T_PRESET_STATUS_NEED_CUSTOM    obs_module_text("Preset.StatusNeedCustom")
#define T_PRESET_STATUS_NAME_EXISTS    obs_module_text("Preset.StatusNameExists")
#define T_PRESET_IMPORT_REPLACE        obs_module_text("Preset.ImportReplace")
#define T_PRESET_CHECK                 obs_module_text("Preset.Check")
#define T_PRESET_STATUS_PREVIEW        obs_module_text("Preset.StatusPreview")
#define T_PRESET_STATUS_PREVIEW_ALL    obs_module_text("Preset.StatusPreviewReplace")
#define T_PRESET_STATUS_PREVIEW_FAILED obs_module_text("Preset.StatusPreviewFailed")
#define T_HOTKEY_TOGGLE                obs_module_text("Hotkey.Toggle")
#define T_HOTKEY_NEXT_PRESET           obs_module_text("Hotkey.NextPreset")
#define T_HOTKEY_PREVIOUS_PRESET       obs_module_text("Hotkey.PreviousPreset")
#define T_HOTKEY_COMPARE               obs_module_text("Hotkey.Compare")
#define T_ERROR_INFO            obs_module_text("ErrorInfo")

#define T_GROUP_DIAGNOSTICS     obs_module_text("Group.Diagnostics")
#if defined(_WIN32)
#define T_DIAGNOSTICS           obs_module_text("Diagnostics.Copy")
#else
#define T_DIAGNOSTICS           obs_module_text("Diagnostics.Save")
#endif
#define T_DIAGNOSTICS_COPIED    obs_module_text("Diagnostics.StatusCopied")
#define T_DIAGNOSTICS_SAVED     obs_module_text("Diagnostics.StatusSaved")
#define T_DIAGNOSTICS_FAILED    obs_module_text("Diagnostics.StatusFailed")

#define T_GROUP_SMOOTHING       obs_module_text("Group.Smoothing")
#define T_AMOUNT                obs_module_text("Smoothing.Amount")
#define T_RADIUS                obs_module_text("Smoothing.Radius")
#define T_DETAIL                obs_module_text("Smoothing.Detail")
#define T_SKIN_DETECT           obs_module_text("Smoothing.SkinDetect")
#define T_SKIN_SENSITIVITY      obs_module_text("Smoothing.SkinSensitivity")
#define T_MASK_FEATHER          obs_module_text("Smoothing.MaskFeather")
#define T_MASK_CONTRAST         obs_module_text("Smoothing.MaskContrast")
#define T_MASK_PREVIEW          obs_module_text("Smoothing.MaskPreview")

#define T_GROUP_COMPLEXION      obs_module_text("Group.Complexion")
#define T_BRIGHTNESS            obs_module_text("Complexion.Brightness")
#define T_WARMTH                obs_module_text("Complexion.Warmth")
#define T_SATURATION            obs_module_text("Complexion.Saturation")
#define T_ROSY                  obs_module_text("Complexion.Rosy")
#define T_EVEN_TONE             obs_module_text("Complexion.EvenTone")

#define T_GROUP_DETAIL          obs_module_text("Group.Detail")
#define T_CLARITY               obs_module_text("Detail.Clarity")
#define T_GLOW                  obs_module_text("Detail.Glow")
#define T_LIGHT_BALANCE         obs_module_text("Detail.LightBalance")

#define T_GROUP_FACE            obs_module_text("Group.Face")
#define T_FACE_AWARE            obs_module_text("Face.Enable")
#define T_FACE_ASSIST           obs_module_text("Face.Assist")
#define T_TEMPORAL              obs_module_text("Face.Temporal")
#define T_TEETH                 obs_module_text("Face.Teeth")
#define T_EYES                  obs_module_text("Face.Eyes")
#define T_UNDER_EYE             obs_module_text("Face.UnderEye")
#define T_ZONE_PREVIEW          obs_module_text("Face.ZonePreview")
#define T_FACE_MANUAL           obs_module_text("Face.Manual")
#define T_FACE_CX               obs_module_text("Face.CenterX")
#define T_FACE_CY               obs_module_text("Face.CenterY")
#define T_FACE_W                obs_module_text("Face.Width")
#define T_FACE_H                obs_module_text("Face.Height")

#define T_GROUP_ADVANCED        obs_module_text("Group.Advanced")
#define T_STRENGTH              obs_module_text("Master.Strength")
#define T_QUALITY               obs_module_text("Advanced.Quality")
#define T_SPLIT_VIEW            obs_module_text("Advanced.SplitView")
#define T_SPLIT_POSITION        obs_module_text("Advanced.SplitPosition")
#define T_OPACITY               obs_module_text("Advanced.Opacity")
#define T_ANTI_BANDING          obs_module_text("Advanced.AntiBanding")
#define T_RESET_GROUP           obs_module_text("Group.Reset")
#define T_STATUS_GROUP_RESET    obs_module_text("Group.StatusReset")

#define T_QUALITY_FAST          obs_module_text("Quality.Fast")
#define T_QUALITY_BALANCED      obs_module_text("Quality.Balanced")
#define T_QUALITY_HIGH          obs_module_text("Quality.High")

#define T_SPLIT_LAYOUT          obs_module_text("Advanced.SplitLayout")
#define T_SPLIT_LEFT            obs_module_text("Split.Left")
#define T_SPLIT_RIGHT           obs_module_text("Split.Right")
#define T_SPLIT_TOP             obs_module_text("Split.Top")
#define T_SPLIT_BOTTOM          obs_module_text("Split.Bottom")

#define T_REFRESH_STATS         obs_module_text("Diagnostics.RefreshStats")
#define T_STATS_FORMAT          obs_module_text("Diagnostics.StatsFormat")
#define T_STATS_FORMAT_NO_SKIN  obs_module_text("Diagnostics.StatsFormatNoSkin")
#define T_STATS_UNAVAILABLE     obs_module_text("Diagnostics.StatsUnavailable")
#define T_FACE_LOCKED           obs_module_text("Diagnostics.FaceLocked")
#define T_FACE_ASSIST_STATE     obs_module_text("Diagnostics.FaceAssist")
#define T_FACE_MANUAL_STATE     obs_module_text("Diagnostics.FaceManual")
#define T_FACE_SEARCHING        obs_module_text("Diagnostics.FaceSearching")
#define T_FACE_OFF              obs_module_text("Diagnostics.FaceOff")

/* clang-format on */

#define FACE_READBACK_INTERVAL 6
#define LIGHT_READBACK_INTERVAL 6
/* Face assist runs its CNN on a downscaled copy roughly twice per second.
 * The readback is small (<= 320 px on the long edge) and the inference runs on
 * the detector's own thread, so the render thread only copies pixels. */
#define DETECT_READBACK_INTERVAL 15
#define DETECT_MAX_SIZE 320
#define LANDMARK_HOLD_UPDATES 4
/* The tuning readout is only glanced at, but it should be current when the
 * properties page is opened.  One tiny readback per second is cheap enough to
 * run unconditionally. */
#define STATS_READBACK_INTERVAL 30
#define FACE_HOLD_UPDATES 5
#define FACE_GRID_WIDTH 64
#define FACE_GRID_MAX_HEIGHT 64

enum beauty_quality {
	BEAUTY_QUALITY_FAST,
	BEAUTY_QUALITY_BALANCED,
	BEAUTY_QUALITY_HIGH,
};

static const char *beauty_technique(enum beauty_quality quality);

struct beauty_filter {
	obs_source_t *context;
	obs_hotkey_id toggle_hotkey;
	obs_hotkey_id next_preset_hotkey;
	obs_hotkey_id previous_preset_hotkey;
	obs_hotkey_id compare_hotkey;
	gs_effect_t *effect;

	gs_eparam_t *p_image;
	gs_eparam_t *p_mask_tex;
	gs_eparam_t *p_history_tex;
	gs_eparam_t *p_base_tex;

	gs_eparam_t *p_texel_size;
	gs_eparam_t *p_analysis_texel;
	gs_eparam_t *p_radius;
	gs_eparam_t *p_amount;
	gs_eparam_t *p_detail;
	gs_eparam_t *p_skin_detect;
	gs_eparam_t *p_skin_sensitivity;
	gs_eparam_t *p_mask_feather;
	gs_eparam_t *p_mask_contrast;
	gs_eparam_t *p_brightness;
	gs_eparam_t *p_warmth;
	gs_eparam_t *p_saturation;
	gs_eparam_t *p_rosy;
	gs_eparam_t *p_even_tone;
	gs_eparam_t *p_clarity;
	gs_eparam_t *p_glow;
	gs_eparam_t *p_light_balance;
	gs_eparam_t *p_auto_gain;
	gs_eparam_t *p_strength;
	gs_eparam_t *p_opacity;
	gs_eparam_t *p_mask_preview;
	gs_eparam_t *p_split_view;
	gs_eparam_t *p_split_position;
	gs_eparam_t *p_split_axis;
	gs_eparam_t *p_split_flip;

	gs_eparam_t *p_temporal_strength;
	gs_eparam_t *p_history_valid;
	gs_eparam_t *p_use_mask_tex;
	gs_eparam_t *p_face_aware;
	gs_eparam_t *p_face_valid;
	gs_eparam_t *p_face_center;
	gs_eparam_t *p_face_size;
	gs_eparam_t *p_landmark_valid;
	gs_eparam_t *p_eye_zones;
	gs_eparam_t *p_mouth_zone;
	gs_eparam_t *p_teeth_whiten;
	gs_eparam_t *p_eye_brighten;
	gs_eparam_t *p_under_eye;
	gs_eparam_t *p_zone_preview;
	gs_eparam_t *p_hdr_scale;
	gs_eparam_t *p_is_hdr;
	gs_eparam_t *p_base_valid;
	gs_eparam_t *p_dither;

	/* Graphics resources, created lazily on the render thread. */
	gs_texrender_t *src_texrender;
	gs_texrender_t *analysis_texrender;
	gs_texrender_t *base_texrender;
	gs_stagesurf_t *analysis_stage;
	gs_texture_t *white_tex;

	/* Face assist readback: a small RGBA copy of the frame that the
	 * detector thread turns into BGR.  Kept separate from the 64x64 mask
	 * analysis because the CNN needs more pixels. */
	gs_texrender_t *detect_texrender;
	gs_stagesurf_t *detect_stage;
	struct beauty_face_detector *detector;
	gs_texrender_t *mask_texrender[2];

	float amount;
	float radius;
	float detail;
	float skin_sensitivity;
	float mask_feather;
	float mask_contrast;
	float brightness;
	float warmth;
	float saturation;
	float rosy;
	float even_tone;
	float clarity;
	float glow;
	float light_balance;
	float strength;
	float opacity;

	/* Measured exposure gain for the automatic light balance.  Smoothed
	 * between analysis updates so the image follows the subject. */
	float auto_gain;

	float temporal_strength;
	float teeth_whiten;
	float eye_brighten;
	float under_eye;

	float face_cx;
	float face_cy;
	float face_w;
	float face_h;
	float split_position;

	float dither_strength;
	float stats_skin_coverage;
	float stats_frame_luma;

	enum beauty_quality quality;
	enum beauty_quality quality_at_alloc;
	enum gs_color_space space;
	enum gs_color_format src_format;

	uint32_t detect_width;
	uint32_t detect_height;
	uint32_t width;
	uint32_t height;
	uint32_t mask_width;
	uint32_t mask_height;
	uint32_t analysis_width;
	uint32_t analysis_height;
	uint32_t base_width;
	uint32_t base_height;
	uint32_t base_divisor;
	uint32_t frame_counter;
	int mask_index;
	int landmark_miss_updates;
	int face_miss_updates;

	struct beauty_face_region auto_face;
	struct beauty_face_landmarks landmarks;

	/* Flags last so the compiler does not insert padding between the
	 * pointer/float fields above.  The strings close the struct because
	 * their byte alignment fills the tail. */
	bool compare_was_enabled;
	bool auto_gain_valid;
	bool skin_detect;
	bool mask_preview;
	bool split_view;
	bool split_axis_horizontal;
	bool split_flip;
	bool face_aware;
	bool zone_preview;
	bool face_assist;
	bool face_manual;
	bool anti_banding;
	/* The staged copies are mapped on the next rendered frame instead of
	 * the frame that submitted them, so Map never waits on a copy that was
	 * just queued. */
	bool analysis_stage_pending;
	bool detect_stage_pending;
	bool landmark_valid;
	bool resources_ready;
	bool effect_failed;
	bool resource_failed;
	bool history_valid;
	bool stats_valid;
	bool auto_face_valid;

	char preset_status[512];
	char diagnostics_status[BEAUTY_DIAGNOSTICS_PATH_MAX + 192];
	char stats_status[192];
};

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

static void beauty_draw_technique(struct beauty_filter *filter, const char *name, uint32_t width,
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

static void beauty_consume_analysis(struct beauty_filter *filter)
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

static void beauty_analyse_mask(struct beauty_filter *filter, gs_texture_t *mask_tex)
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
static void beauty_consume_detect(struct beauty_filter *filter)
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
static void beauty_analyse_face(struct beauty_filter *filter, gs_texture_t *src_tex,
				float hdr_scale)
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

static void beauty_render(void *data, gs_effect_t *unused)
{
	struct beauty_filter *filter = data;
	obs_source_t *target;
	obs_source_t *parent;
	uint32_t width;
	uint32_t height;
	uint32_t target_flags;
	struct vec2 texel;
	struct vec2 face_center;
	struct vec2 face_size;
	gs_texture_t *src_tex;
	gs_texture_t *mask_tex;
	float radius_scale;
	float radius;
	float hdr_scale = 1.0f;
	bool is_hdr = false;
	bool need_mask;
	bool use_mask_tex = false;
	bool mask_rendered = false;
	bool face_valid = false;
	float face_cx = 0.0f;
	float face_cy = 0.0f;
	float face_hw = 0.0f;
	float face_hh = 0.0f;
	bool landmark_render_valid = false;
	struct vec4 eye_zones;
	struct vec4 mouth_zone;
	bool split_linear;

	UNUSED_PARAMETER(unused);

	vec2_zero(&face_center);
	vec2_zero(&face_size);
	vec4_zero(&eye_zones);
	vec4_zero(&mouth_zone);

	if (!filter->effect) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	target = obs_filter_get_target(filter->context);
	parent = obs_filter_get_parent(filter->context);
	if (!target || !parent) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	width = obs_source_get_base_width(target);
	height = obs_source_get_base_height(target);
	if (!width || !height) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const enum gs_color_space preferred_spaces[] = {
		GS_CS_SRGB,
		GS_CS_SRGB_16F,
		GS_CS_709_EXTENDED,
		GS_CS_709_SCRGB,
	};
	const enum gs_color_space source_space =
		obs_source_get_color_space(target, OBS_COUNTOF(preferred_spaces), preferred_spaces);

	if (source_space != GS_CS_SRGB && source_space != GS_CS_SRGB_16F &&
	    source_space != GS_CS_709_EXTENDED && source_space != GS_CS_709_SCRGB) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	/* Capture directly into the current output space.  OBS converts the
	 * source (including HDR tonemapping/scaling) while rendering it into
	 * this texrender, so the main pass always writes values in the same
	 * space as the target. */
	const enum gs_color_space output_space = gs_get_color_space();

	if (!beauty_ensure_resources(filter, width, height, output_space)) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	/* Consume the analysis staged on the previous frame before submitting
	 * new GPU work, so the Map call never waits on a fresh copy. */
	beauty_consume_analysis(filter);
	beauty_consume_detect(filter);

	/* 1. Capture the source into a texture we control. */
	gs_texrender_reset(filter->src_texrender);
	gs_blend_state_push();
	gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE,
				   GS_BLEND_INVSRCALPHA);
	if (gs_texrender_begin_with_color_space(filter->src_texrender, width, height,
						output_space)) {
		struct vec4 clear_color;
		vec4_zero(&clear_color);
		gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);

		gs_ortho(0.0f, (float)width, 0.0f, (float)height, -100.0f, 100.0f);

		target_flags = obs_source_get_output_flags(target);
		if (target == parent && !(target_flags & OBS_SOURCE_CUSTOM_DRAW) &&
		    !(target_flags & OBS_SOURCE_ASYNC))
			obs_source_default_render(target);
		else
			obs_source_video_render(target);

		gs_texrender_end(filter->src_texrender);
	}
	gs_blend_state_pop();

	src_tex = gs_texrender_get_texture(filter->src_texrender);
	if (!src_tex) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const bool previous_linear = gs_set_linear_srgb(true);
	if (filter->p_image) {
		if (gs_is_srgb_format(filter->src_format))
			gs_effect_set_texture_srgb(filter->p_image, src_tex);
		else
			gs_effect_set_texture(filter->p_image, src_tex);
	}

	vec2_set(&texel, 1.0f / (float)width, 1.0f / (float)height);
	radius_scale = (float)height / 1080.0f;
	if (radius_scale < 0.25f)
		radius_scale = 0.25f;
	radius = filter->radius * radius_scale;

	is_hdr = beauty_space_is_extended(output_space);
	if (output_space == GS_CS_709_SCRGB) {
		float sdr_white = obs_get_video_sdr_white_level();
		if (sdr_white < 1.0f)
			sdr_white = 300.0f;
		hdr_scale = 80.0f / sdr_white;
	}

	/* hdr_scale is needed by the base pass even when the mask is disabled. */
	if (filter->p_hdr_scale)
		gs_effect_set_float(filter->p_hdr_scale, hdr_scale);

	/* The mask pass also carries the luma used by the light balance, so it
	 * has to run whenever that control is on, even with skin detection
	 * disabled. */
	need_mask = filter->skin_detect || filter->face_aware || filter->teeth_whiten > 0.0001f ||
		    filter->eye_brighten > 0.0001f || filter->light_balance > 0.0001f;

	/* 2. Skin mask + temporal stabilisation (half resolution). */
	if (need_mask) {
		const bool previous_fb = gs_framebuffer_srgb_enabled();
		gs_texture_t *history_tex = filter->white_tex;
		const int write_index = filter->mask_index;

		if (filter->history_valid)
			history_tex =
				gs_texrender_get_texture(filter->mask_texrender[write_index ^ 1]);
		if (!history_tex)
			history_tex = filter->white_tex;

		if (filter->p_history_tex)
			gs_effect_set_texture(filter->p_history_tex, history_tex);
		if (filter->p_texel_size)
			gs_effect_set_vec2(filter->p_texel_size, &texel);
		if (filter->p_skin_sensitivity)
			gs_effect_set_float(filter->p_skin_sensitivity, filter->skin_sensitivity);
		if (filter->p_temporal_strength)
			gs_effect_set_float(filter->p_temporal_strength, filter->temporal_strength);
		if (filter->p_history_valid)
			gs_effect_set_float(filter->p_history_valid,
					    filter->history_valid ? 1.0f : 0.0f);
		if (filter->p_hdr_scale)
			gs_effect_set_float(filter->p_hdr_scale, hdr_scale);

		face_valid = false;
		if (filter->face_aware) {
			if (filter->face_manual) {
				face_valid = true;
				face_cx = filter->face_cx;
				face_cy = filter->face_cy;
				face_hw = filter->face_w * 0.5f;
				face_hh = filter->face_h * 0.5f;
			} else if (filter->auto_face_valid) {
				face_valid = true;
				face_cx = filter->auto_face.center_x;
				face_cy = filter->auto_face.center_y;
				face_hw = filter->auto_face.half_w;
				face_hh = filter->auto_face.half_h;
			}
		}
		vec2_set(&face_center, face_cx, face_cy);
		vec2_set(&face_size, face_hw, face_hh);
		if (filter->face_aware && !filter->face_manual && filter->landmark_valid &&
		    filter->landmarks.valid) {
			landmark_render_valid = true;
			eye_zones.x = filter->landmarks.eye_right_x;
			eye_zones.y = filter->landmarks.eye_right_y;
			eye_zones.z = filter->landmarks.eye_left_x;
			eye_zones.w = filter->landmarks.eye_left_y;
			mouth_zone.x = filter->landmarks.mouth_x;
			mouth_zone.y = filter->landmarks.mouth_y;
			mouth_zone.z = filter->landmarks.mouth_half_w;
		}
		if (filter->p_face_valid)
			gs_effect_set_float(filter->p_face_valid, face_valid ? 1.0f : 0.0f);
		if (filter->p_face_aware)
			gs_effect_set_float(filter->p_face_aware, filter->face_aware ? 1.0f : 0.0f);
		if (filter->p_face_center)
			gs_effect_set_vec2(filter->p_face_center, &face_center);
		if (filter->p_face_size)
			gs_effect_set_vec2(filter->p_face_size, &face_size);
		if (filter->p_landmark_valid)
			gs_effect_set_float(filter->p_landmark_valid,
					    landmark_render_valid ? 1.0f : 0.0f);
		if (filter->p_eye_zones)
			gs_effect_set_vec4(filter->p_eye_zones, &eye_zones);
		if (filter->p_mouth_zone)
			gs_effect_set_vec4(filter->p_mouth_zone, &mouth_zone);

		gs_enable_framebuffer_srgb(false);
		gs_blend_state_push();
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);

		gs_texrender_reset(filter->mask_texrender[write_index]);
		if (gs_texrender_begin(filter->mask_texrender[write_index], filter->mask_width,
				       filter->mask_height)) {
			gs_ortho(0.0f, (float)filter->mask_width, 0.0f, (float)filter->mask_height,
				 -100.0f, 100.0f);
			beauty_draw_technique(filter, "MaskPass", filter->mask_width,
					      filter->mask_height, src_tex);
			gs_texrender_end(filter->mask_texrender[write_index]);
			mask_rendered = true;
		}

		gs_blend_state_pop();
		gs_enable_framebuffer_srgb(previous_fb);

		mask_tex = gs_texrender_get_texture(filter->mask_texrender[write_index]);
		if (mask_rendered && mask_tex) {
			use_mask_tex = true;
			filter->history_valid = true;
			filter->mask_index ^= 1;
		} else {
			mask_tex = filter->white_tex;
			use_mask_tex = false;
		}
	} else {
		mask_tex = filter->white_tex;
		filter->history_valid = false;
	}

	/* The tiny readback drives the face box and the automatic light
	 * balance.  It is <= 64x64 RGBA and never touches a full-resolution
	 * frame, so it can run a few times per second on either path. */
	filter->frame_counter++;
	{
		const bool face_tick = use_mask_tex && filter->face_aware && !filter->face_manual &&
				       (filter->frame_counter % FACE_READBACK_INTERVAL) == 0;
		const bool light_tick = filter->light_balance > 0.0001f &&
					(filter->frame_counter % LIGHT_READBACK_INTERVAL) == 0;
		const bool stats_tick = (filter->frame_counter % STATS_READBACK_INTERVAL) == 0;
		const bool detect_tick = filter->face_aware && filter->face_assist &&
					 filter->detector && !filter->face_manual &&
					 (filter->frame_counter % DETECT_READBACK_INTERVAL) == 0;

		if (face_tick || light_tick || stats_tick)
			beauty_analyse_mask(filter, mask_tex);
		if (detect_tick)
			beauty_analyse_face(filter, src_tex, hdr_scale);
	}

	/* 3. Low-resolution bilateral base for frequency separation.  This is
	 * skipped when smoothing is off or when the GPU refused the extra
	 * render target; the main shader then falls back to a full-resolution
	 * bilateral kernel. */
	bool base_rendered = false;
	gs_texture_t *base_tex = NULL;
	if (filter->base_texrender && filter->amount > 0.0001f && radius > 0.01f) {
		struct vec2 base_texel;
		const float base_radius = radius / (float)filter->base_divisor;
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
			gs_effect_set_float(filter->p_hdr_scale, hdr_scale);

		if (filter->p_image) {
			if (gs_is_srgb_format(filter->src_format))
				gs_effect_set_texture_srgb(filter->p_image, src_tex);
			else
				gs_effect_set_texture(filter->p_image, src_tex);
		}

		gs_enable_framebuffer_srgb(false);
		gs_blend_state_push();
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);

		gs_texrender_reset(filter->base_texrender);
		if (gs_texrender_begin(filter->base_texrender, filter->base_width,
				       filter->base_height)) {
			gs_ortho(0.0f, (float)filter->base_width, 0.0f, (float)filter->base_height,
				 -100.0f, 100.0f);
			beauty_draw_technique(filter, "BlurBase", filter->base_width,
					      filter->base_height, src_tex);
			gs_texrender_end(filter->base_texrender);

			base_tex = gs_texrender_get_texture(filter->base_texrender);
			base_rendered = base_tex != NULL;
		}

		gs_blend_state_pop();
		gs_enable_framebuffer_srgb(previous_fb);
	}

	/* 4. Main processing pass. */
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
		gs_effect_set_texture(filter->p_mask_tex, mask_tex);
	if (filter->p_texel_size)
		gs_effect_set_vec2(filter->p_texel_size, &texel);
	if (filter->p_radius)
		gs_effect_set_float(filter->p_radius, radius);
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
	if (filter->p_brightness)
		gs_effect_set_float(filter->p_brightness, filter->brightness);
	if (filter->p_warmth)
		gs_effect_set_float(filter->p_warmth, filter->warmth);
	if (filter->p_saturation)
		gs_effect_set_float(filter->p_saturation, filter->saturation);
	if (filter->p_rosy)
		gs_effect_set_float(filter->p_rosy, filter->rosy);
	if (filter->p_even_tone)
		gs_effect_set_float(filter->p_even_tone, filter->even_tone);
	if (filter->p_clarity)
		gs_effect_set_float(filter->p_clarity, filter->clarity);
	if (filter->p_glow)
		gs_effect_set_float(filter->p_glow, filter->glow);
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
		gs_effect_set_float(filter->p_use_mask_tex, use_mask_tex ? 1.0f : 0.0f);
	if (filter->p_face_valid)
		gs_effect_set_float(filter->p_face_valid, face_valid ? 1.0f : 0.0f);
	if (filter->p_face_aware)
		gs_effect_set_float(filter->p_face_aware, filter->face_aware ? 1.0f : 0.0f);
	if (filter->p_face_center)
		gs_effect_set_vec2(filter->p_face_center, &face_center);
	if (filter->p_face_size)
		gs_effect_set_vec2(filter->p_face_size, &face_size);
	if (filter->p_landmark_valid)
		gs_effect_set_float(filter->p_landmark_valid, landmark_render_valid ? 1.0f : 0.0f);
	if (filter->p_eye_zones)
		gs_effect_set_vec4(filter->p_eye_zones, &eye_zones);
	if (filter->p_mouth_zone)
		gs_effect_set_vec4(filter->p_mouth_zone, &mouth_zone);
	if (filter->p_teeth_whiten)
		gs_effect_set_float(filter->p_teeth_whiten, filter->teeth_whiten);
	if (filter->p_eye_brighten)
		gs_effect_set_float(filter->p_eye_brighten, filter->eye_brighten);
	if (filter->p_under_eye)
		gs_effect_set_float(filter->p_under_eye, filter->under_eye);
	if (filter->p_zone_preview)
		gs_effect_set_float(filter->p_zone_preview, filter->zone_preview ? 1.0f : 0.0f);
	if (filter->p_hdr_scale)
		gs_effect_set_float(filter->p_hdr_scale, hdr_scale);
	if (filter->p_is_hdr)
		gs_effect_set_float(filter->p_is_hdr, is_hdr ? 1.0f : 0.0f);

	/* Rebind the captured frame right before the main pass: switching
	 * techniques resets the texture unit bindings in some backends. */
	if (filter->p_image) {
		if (gs_is_srgb_format(filter->src_format))
			gs_effect_set_texture_srgb(filter->p_image, src_tex);
		else
			gs_effect_set_texture(filter->p_image, src_tex);
	}

	split_linear = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);

	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	beauty_draw_technique(filter, beauty_technique(filter->quality), 0, 0, src_tex);
	gs_blend_state_pop();

	gs_enable_framebuffer_srgb(split_linear);
	gs_set_linear_srgb(previous_linear);
}

static bool beauty_is_visible(obs_properties_t *props, const char *name, bool visible)
{
	obs_property_t *property = obs_properties_get(props, name);
	if (property)
		obs_property_set_visible(property, visible);
	return true;
}

static void beauty_update_visibility(obs_properties_t *props, bool skin_detect, bool face_aware,
				     bool face_manual);

static void beauty_set_status(struct beauty_filter *filter, const char *text)
{
	if (!filter)
		return;

	if (!text) {
		filter->preset_status[0] = '\0';
		return;
	}

	(void)snprintf(filter->preset_status, sizeof(filter->preset_status), "%s", text);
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

static void beauty_set_defaults_as_values(obs_data_t *settings)
{
	const struct beauty_preset *preset = beauty_preset_find("default");

	if (preset)
		beauty_preset_apply(settings, preset);

	obs_data_set_bool(settings, S_SKIN_DETECT, true);
	obs_data_set_bool(settings, S_MASK_PREVIEW, false);
	obs_data_set_bool(settings, S_ZONE_PREVIEW, false);
	obs_data_set_bool(settings, S_FACE_MANUAL, false);
	obs_data_set_double(settings, S_FACE_CX, 0.50);
	obs_data_set_double(settings, S_FACE_CY, 0.45);
	obs_data_set_double(settings, S_FACE_W, 0.32);
	obs_data_set_double(settings, S_FACE_H, 0.42);
	obs_data_set_double(settings, S_LIGHT_BALANCE, 0.35);
	obs_data_set_double(settings, S_STRENGTH, 1.0);
	obs_data_set_bool(settings, S_SPLIT_VIEW, false);
	obs_data_set_double(settings, S_SPLIT_POSITION, 0.5);
	obs_data_set_double(settings, S_OPACITY, 1.0);
	obs_data_set_string(settings, S_PRESET, "default");
	obs_data_set_string(settings, S_PRESET_NAME, "");
}

static struct beauty_filter *properties_filter(obs_properties_t *props, void *data)
{
	struct beauty_filter *filter = obs_properties_get_param(props);

	return filter ? filter : data;
}

static bool reset_settings_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	obs_data_t *settings;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	beauty_set_defaults_as_values(settings);
	beauty_set_status(filter, T_PRESET_STATUS_RESET);
	obs_source_update(filter->context, settings);

	obs_data_release(settings);
	return true;
}

/* Builds the bug-report block and puts it where the user can get it without
 * the plugin ever opening a socket: the clipboard on Windows, a text file
 * next to the OBS configuration everywhere else. */
static bool diagnostics_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	char report[BEAUTY_DIAGNOSTICS_MAX];
	char path[BEAUTY_DIAGNOSTICS_PATH_MAX];
	size_t length;

	UNUSED_PARAMETER(property);

	if (!filter)
		return false;

	length = beauty_diagnostics_build(report, sizeof(report), filter->context);
	if (length == 0) {
		(void)snprintf(filter->diagnostics_status, sizeof(filter->diagnostics_status), "%s",
			       T_DIAGNOSTICS_FAILED);
		blog(LOG_WARNING, "[obs-beauty-filter] could not format the diagnostics report");
		return true;
	}

	if (beauty_diagnostics_copy(report)) {
		(void)snprintf(filter->diagnostics_status, sizeof(filter->diagnostics_status), "%s",
			       T_DIAGNOSTICS_COPIED);
		blog(LOG_INFO, "[obs-beauty-filter] diagnostics copied to the clipboard");
	} else if (beauty_diagnostics_save(report, path, sizeof(path))) {
		(void)snprintf(filter->diagnostics_status, sizeof(filter->diagnostics_status),
			       T_DIAGNOSTICS_SAVED, path);
		blog(LOG_INFO, "[obs-beauty-filter] diagnostics saved to '%s'", path);
	} else {
		(void)snprintf(filter->diagnostics_status, sizeof(filter->diagnostics_status), "%s",
			       T_DIAGNOSTICS_FAILED);
		blog(LOG_WARNING, "[obs-beauty-filter] could not save the diagnostics report");
	}

	return true;
}

/* Builds the one-line tuning readout shown in the Diagnostics group.  The
 * values come from the tiny analysis readback, so they describe the same mask
 * the shader is using rather than a separate sample. */
static void beauty_format_stats(struct beauty_filter *filter)
{
	const char *face;

	if (!filter)
		return;

	if (!filter->face_aware)
		face = T_FACE_OFF;
	else if (filter->face_manual)
		face = T_FACE_MANUAL_STATE;
	else if (filter->face_assist && filter->landmark_valid)
		face = T_FACE_ASSIST_STATE;
	else if (filter->auto_face_valid)
		face = T_FACE_LOCKED;
	else
		face = T_FACE_SEARCHING;

	if (filter->skin_detect)
		(void)snprintf(filter->stats_status, sizeof(filter->stats_status), T_STATS_FORMAT,
			       100.0 * (double)filter->stats_skin_coverage, face,
			       filter->auto_gain_valid ? (double)filter->auto_gain : 1.0,
			       (double)filter->stats_frame_luma);
	else
		(void)snprintf(filter->stats_status, sizeof(filter->stats_status),
			       T_STATS_FORMAT_NO_SKIN, face,
			       filter->auto_gain_valid ? (double)filter->auto_gain : 1.0,
			       (double)filter->stats_frame_luma);
}

static bool refresh_stats_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);

	UNUSED_PARAMETER(property);

	if (!filter)
		return false;

	beauty_format_stats(filter);
	return true;
}

static bool save_preset_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	char name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	obs_data_t *settings;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	if (!beauty_custom_preset_name_normalise(obs_data_get_string(settings, S_PRESET_NAME), name,
						 sizeof(name))) {
		beauty_set_status(filter, T_PRESET_STATUS_BAD);
	} else if (!beauty_custom_preset_save(name, settings)) {
		beauty_set_status(filter, T_PRESET_STATUS_WRITE);
	} else {
		char id[sizeof(BEAUTY_CUSTOM_PREFIX) + BEAUTY_CUSTOM_PRESET_MAX_NAME];

		(void)snprintf(id, sizeof(id), "%s%s", BEAUTY_CUSTOM_PREFIX, name);
		obs_data_set_string(settings, S_PRESET_NAME, name);
		obs_data_set_string(settings, S_PRESET, id);
		(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
			       T_PRESET_STATUS_SAVED, name);
		obs_source_update(filter->context, settings);
	}

	obs_data_release(settings);
	return true;
}

static bool delete_preset_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	char name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	const char *current;
	obs_data_t *settings;
	bool have_name;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	current = obs_data_get_string(settings, S_PRESET);
	have_name = beauty_preset_is_custom_id(current) &&
		    beauty_custom_preset_name_normalise(beauty_preset_custom_name(current), name,
							sizeof(name));
	if (!have_name)
		have_name = beauty_custom_preset_name_normalise(
			obs_data_get_string(settings, S_PRESET_NAME), name, sizeof(name));

	if (!have_name) {
		beauty_set_status(filter, T_PRESET_STATUS_BAD);
	} else if (!beauty_custom_preset_delete(name)) {
		beauty_set_status(filter, T_PRESET_STATUS_MISSING);
	} else {
		if (beauty_preset_is_custom_id(current) &&
		    !beauty_custom_preset_exists(beauty_preset_custom_name(current)))
			obs_data_set_string(settings, S_PRESET, "custom");
		(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
			       T_PRESET_STATUS_DELETED, name);
		obs_source_update(filter->context, settings);
	}

	obs_data_release(settings);
	return true;
}

static bool current_custom_preset_name(obs_data_t *settings, char *out, size_t out_size)
{
	const char *id = obs_data_get_string(settings, S_PRESET);

	if (!beauty_preset_is_custom_id(id))
		return false;

	return beauty_custom_preset_name_normalise(beauty_preset_custom_name(id), out, out_size);
}

static const char *preset_operation_error(enum beauty_custom_preset_result result)
{
	switch (result) {
	case BEAUTY_CUSTOM_PRESET_INVALID_NAME:
		return T_PRESET_STATUS_BAD;
	case BEAUTY_CUSTOM_PRESET_NOT_FOUND:
		return T_PRESET_STATUS_MISSING;
	case BEAUTY_CUSTOM_PRESET_NAME_EXISTS:
		return T_PRESET_STATUS_NAME_EXISTS;
	case BEAUTY_CUSTOM_PRESET_WRITE_FAILED:
		return T_PRESET_STATUS_WRITE;
	case BEAUTY_CUSTOM_PRESET_OK:
		break;
	}

	return T_PRESET_STATUS_WRITE;
}

static bool rename_preset_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	char old_name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	char new_name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	enum beauty_custom_preset_result result;
	obs_data_t *settings;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	if (!current_custom_preset_name(settings, old_name, sizeof(old_name))) {
		beauty_set_status(filter, T_PRESET_STATUS_NEED_CUSTOM);
	} else if (!beauty_custom_preset_name_normalise(
			   obs_data_get_string(settings, S_PRESET_NAME), new_name,
			   sizeof(new_name))) {
		beauty_set_status(filter, T_PRESET_STATUS_BAD);
	} else {
		result = beauty_custom_preset_rename(old_name, new_name);
		if (result != BEAUTY_CUSTOM_PRESET_OK) {
			beauty_set_status(filter, preset_operation_error(result));
		} else {
			char id[sizeof(BEAUTY_CUSTOM_PREFIX) + BEAUTY_CUSTOM_PRESET_MAX_NAME];

			(void)snprintf(id, sizeof(id), "%s%s", BEAUTY_CUSTOM_PREFIX, new_name);
			obs_data_set_string(settings, S_PRESET_NAME, new_name);
			obs_data_set_string(settings, S_PRESET, id);
			(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
				       T_PRESET_STATUS_RENAMED, new_name);
			obs_source_update(filter->context, settings);
		}
	}

	obs_data_release(settings);
	return true;
}

static bool duplicate_preset_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	char source_name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	char new_name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	enum beauty_custom_preset_result result;
	obs_data_t *settings;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	if (!current_custom_preset_name(settings, source_name, sizeof(source_name))) {
		beauty_set_status(filter, T_PRESET_STATUS_NEED_CUSTOM);
	} else if (!beauty_custom_preset_name_normalise(
			   obs_data_get_string(settings, S_PRESET_NAME), new_name,
			   sizeof(new_name))) {
		beauty_set_status(filter, T_PRESET_STATUS_BAD);
	} else {
		result = beauty_custom_preset_duplicate(source_name, new_name);
		if (result != BEAUTY_CUSTOM_PRESET_OK) {
			beauty_set_status(filter, preset_operation_error(result));
		} else {
			char id[sizeof(BEAUTY_CUSTOM_PREFIX) + BEAUTY_CUSTOM_PRESET_MAX_NAME];

			(void)snprintf(id, sizeof(id), "%s%s", BEAUTY_CUSTOM_PREFIX, new_name);
			obs_data_set_string(settings, S_PRESET_NAME, new_name);
			obs_data_set_string(settings, S_PRESET, id);
			(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
				       T_PRESET_STATUS_DUPLICATED, new_name);
			obs_source_update(filter->context, settings);
		}
	}

	obs_data_release(settings);
	return true;
}

static bool sort_presets_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	obs_data_t *settings;
	size_t count;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	if (!beauty_custom_presets_sort()) {
		beauty_set_status(filter, T_PRESET_STATUS_WRITE);
	} else {
		count = beauty_custom_preset_count();
		(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
			       T_PRESET_STATUS_SORTED, (int)count);
		obs_source_update(filter->context, settings);
	}

	obs_data_release(settings);
	return true;
}

/* Export/import use OBS' own path property, so the file picker is native on
 * every platform without linking Qt or a platform dialog API. */
static bool export_presets_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	obs_data_t *settings;
	const char *path;
	size_t count;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	path = obs_data_get_string(settings, S_PRESET_EXPORT_PATH);
	count = beauty_custom_preset_count();

	if (!path || !*path) {
		beauty_set_status(filter, T_PRESET_STATUS_PATH_MISSING);
	} else if (count == 0) {
		beauty_set_status(filter, T_PRESET_STATUS_EXPORT_EMPTY);
	} else if (!beauty_custom_presets_export(path)) {
		beauty_set_status(filter, T_PRESET_STATUS_WRITE);
	} else {
		(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
			       T_PRESET_STATUS_EXPORTED, (int)count, path);
		blog(LOG_INFO, "[obs-beauty-filter] exported %d presets to '%s'", (int)count, path);
	}

	obs_data_release(settings);
	return true;
}

static bool check_presets_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	obs_data_t *settings;
	struct beauty_custom_preset_import_summary summary;
	const char *path;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	path = obs_data_get_string(settings, S_PRESET_IMPORT_PATH);
	if (!path || !*path) {
		beauty_set_status(filter, T_PRESET_STATUS_PATH_MISSING);
	} else if (!beauty_custom_presets_inspect(path, &summary)) {
		beauty_set_status(filter, T_PRESET_STATUS_PREVIEW_FAILED);
	} else if (obs_data_get_bool(settings, S_PRESET_IMPORT_REPLACE)) {
		(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
			       T_PRESET_STATUS_PREVIEW_ALL, (int)summary.valid,
			       (int)summary.invalid);
	} else {
		(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
			       T_PRESET_STATUS_PREVIEW, (int)summary.valid, (int)summary.conflicts,
			       (int)summary.invalid);
	}

	obs_data_release(settings);
	return true;
}

static bool import_presets_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	obs_data_t *settings;
	const char *path;
	size_t skipped = 0;
	size_t imported;
	bool write_failed = false;

	UNUSED_PARAMETER(property);

	if (!filter || !filter->context)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	path = obs_data_get_string(settings, S_PRESET_IMPORT_PATH);
	if (!path || !*path) {
		beauty_set_status(filter, T_PRESET_STATUS_PATH_MISSING);
	} else {
		imported = beauty_custom_presets_import(
			path, &skipped, &write_failed,
			obs_data_get_bool(settings, S_PRESET_IMPORT_REPLACE));
		if (write_failed) {
			beauty_set_status(filter, T_PRESET_STATUS_WRITE);
		} else if (imported == 0) {
			beauty_set_status(filter, T_PRESET_STATUS_IMPORT_EMPTY);
		} else if (skipped > 0) {
			(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
				       T_PRESET_STATUS_IMPORT_SKIPPED, (int)imported, (int)skipped,
				       path);
			blog(LOG_INFO,
			     "[obs-beauty-filter] imported %d presets from '%s' (%d skipped)",
			     (int)imported, path, (int)skipped);
		} else {
			(void)snprintf(filter->preset_status, sizeof(filter->preset_status),
				       T_PRESET_STATUS_IMPORTED, (int)imported, path);
			blog(LOG_INFO, "[obs-beauty-filter] imported %d presets from '%s'",
			     (int)imported, path);
		}

		/* Rebuild the properties page so the dropdown lists the new
		 * presets without closing and reopening the filter. */
		if (imported > 0)
			obs_source_update(filter->context, settings);
	}

	obs_data_release(settings);
	return true;
}

static bool beauty_mark_custom(obs_data_t *settings)
{
	const char *preset = obs_data_get_string(settings, S_PRESET);

	if (preset && *preset && strcmp(preset, "custom") != 0) {
		obs_data_set_string(settings, S_PRESET, "custom");
		/* Only the first manual edit needs a property refresh.  Returning
		 * true on every slider tick would rebuild the UI mid-drag. */
		return true;
	}

	return false;
}

static bool setting_modified(obs_properties_t *props, obs_property_t *property,
			     obs_data_t *settings)
{
	beauty_set_status(obs_properties_get_param(props), NULL);
	UNUSED_PARAMETER(property);

	/* OBS rebuilds the whole property page when this returns true.  Doing
	 * that while a slider is being dragged makes the handle jump back and
	 * look like the value cannot be changed, so only the stored preset id
	 * is updated here. */
	beauty_mark_custom(settings);
	return false;
}

static obs_property_t *add_float_setting(obs_properties_t *group, const char *name,
					 const char *text, double min, double max, double step)
{
	obs_property_t *property =
		obs_properties_add_float_slider(group, name, text, min, max, step);
	obs_property_set_modified_callback(property, setting_modified);
	return property;
}

static obs_property_t *add_bool_setting(obs_properties_t *group, const char *name, const char *text)
{
	obs_property_t *property = obs_properties_add_bool(group, name, text);
	obs_property_set_modified_callback(property, setting_modified);
	return property;
}

/* --- Per-group reset ---------------------------------------------------- */

/* Each group gets its own "reset" button so a single experiment (a warmer
 * complexion, a different eye zone) can be undone without losing the rest of
 * the tuning.  The values come from the registered defaults, which are the
 * same numbers "Reset all" uses. */
enum reset_kind {
	RESET_DOUBLE,
	RESET_BOOL,
	RESET_STRING,
};

struct reset_key {
	const char *name;
	enum reset_kind kind;
};

static const struct reset_key reset_smoothing[] = {
	{S_AMOUNT, RESET_DOUBLE},	    {S_RADIUS, RESET_DOUBLE},
	{S_DETAIL, RESET_DOUBLE},	    {S_SKIN_DETECT, RESET_BOOL},
	{S_SKIN_SENSITIVITY, RESET_DOUBLE}, {S_MASK_FEATHER, RESET_DOUBLE},
	{S_MASK_CONTRAST, RESET_DOUBLE},    {S_MASK_PREVIEW, RESET_BOOL},
};

static const struct reset_key reset_complexion[] = {
	{S_BRIGHTNESS, RESET_DOUBLE}, {S_WARMTH, RESET_DOUBLE},	   {S_SATURATION, RESET_DOUBLE},
	{S_ROSY, RESET_DOUBLE},	      {S_EVEN_TONE, RESET_DOUBLE},
};

static const struct reset_key reset_detail[] = {
	{S_CLARITY, RESET_DOUBLE},
	{S_GLOW, RESET_DOUBLE},
	{S_LIGHT_BALANCE, RESET_DOUBLE},
};

static const struct reset_key reset_face[] = {
	{S_FACE_AWARE, RESET_BOOL},   {S_FACE_ASSIST, RESET_BOOL}, {S_TEMPORAL, RESET_DOUBLE},
	{S_TEETH, RESET_DOUBLE},      {S_EYES, RESET_DOUBLE},	   {S_UNDER_EYE, RESET_DOUBLE},
	{S_ZONE_PREVIEW, RESET_BOOL}, {S_FACE_MANUAL, RESET_BOOL}, {S_FACE_CX, RESET_DOUBLE},
	{S_FACE_CY, RESET_DOUBLE},    {S_FACE_W, RESET_DOUBLE},	   {S_FACE_H, RESET_DOUBLE},
};

static const struct reset_key reset_advanced[] = {
	{S_QUALITY, RESET_STRING},	  {S_SPLIT_VIEW, RESET_BOOL},
	{S_SPLIT_POSITION, RESET_DOUBLE}, {S_SPLIT_LAYOUT, RESET_STRING},
	{S_OPACITY, RESET_DOUBLE},	  {S_ANTI_BANDING, RESET_BOOL},
};

static const struct {
	const char *property;
	const struct reset_key *keys;
	size_t count;
} reset_groups[] = {
	{"reset_smoothing", reset_smoothing, OBS_COUNTOF(reset_smoothing)},
	{"reset_complexion", reset_complexion, OBS_COUNTOF(reset_complexion)},
	{"reset_detail", reset_detail, OBS_COUNTOF(reset_detail)},
	{"reset_face", reset_face, OBS_COUNTOF(reset_face)},
	{"reset_advanced", reset_advanced, OBS_COUNTOF(reset_advanced)},
};

static void reset_key_to_default(obs_data_t *settings, const struct reset_key *key)
{
	switch (key->kind) {
	case RESET_DOUBLE:
		obs_data_set_double(settings, key->name,
				    obs_data_get_default_double(settings, key->name));
		break;
	case RESET_BOOL:
		obs_data_set_bool(settings, key->name,
				  obs_data_get_default_bool(settings, key->name));
		break;
	case RESET_STRING:
		obs_data_set_string(settings, key->name,
				    obs_data_get_default_string(settings, key->name));
		break;
	}
}

static bool reset_group_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	struct beauty_filter *filter = properties_filter(props, data);
	const char *name = obs_property_name(property);
	obs_data_t *settings;
	size_t i;
	size_t k;

	if (!filter || !filter->context || !name)
		return false;

	settings = obs_source_get_settings(filter->context);
	if (!settings)
		return false;

	for (i = 0; i < OBS_COUNTOF(reset_groups); i++) {
		if (strcmp(reset_groups[i].property, name) != 0)
			continue;

		for (k = 0; k < reset_groups[i].count; k++)
			reset_key_to_default(settings, &reset_groups[i].keys[k]);

		beauty_mark_custom(settings);
		beauty_set_status(filter, T_STATUS_GROUP_RESET);
		obs_source_update(filter->context, settings);
		break;
	}

	obs_data_release(settings);
	return true;
}

static bool split_view_modified(obs_properties_t *props, obs_property_t *property,
				obs_data_t *settings)
{
	UNUSED_PARAMETER(property);

	beauty_set_status(obs_properties_get_param(props), NULL);
	beauty_mark_custom(settings);
	beauty_is_visible(props, S_SPLIT_POSITION, obs_data_get_bool(settings, S_SPLIT_VIEW));
	beauty_is_visible(props, S_SPLIT_LAYOUT, obs_data_get_bool(settings, S_SPLIT_VIEW));
	return false;
}

static bool preset_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	struct beauty_filter *filter = obs_properties_get_param(props);
	const char *id = obs_data_get_string(settings, S_PRESET);

	UNUSED_PARAMETER(property);

	if (beauty_preset_is_custom_id(id)) {
		const char *name = beauty_preset_custom_name(id);

		if (beauty_custom_preset_apply(settings, name)) {
			obs_data_set_string(settings, S_PRESET_NAME, name);
			beauty_set_status(filter, NULL);
		} else {
			obs_data_set_string(settings, S_PRESET, "custom");
			beauty_set_status(filter, T_PRESET_STATUS_MISSING);
		}
	} else {
		const struct beauty_preset *preset = beauty_preset_find(id);

		if (preset) {
			beauty_preset_apply(settings, preset);
			obs_data_set_string(settings, S_PRESET, preset->id);
			obs_data_set_string(settings, S_PRESET_NAME, "");
			beauty_set_status(filter, NULL);
		} else if (strcmp(id, "custom") == 0) {
			beauty_set_status(filter, NULL);
		}
	}

	beauty_update_visibility(props, obs_data_get_bool(settings, S_SKIN_DETECT),
				 obs_data_get_bool(settings, S_FACE_AWARE),
				 obs_data_get_bool(settings, S_FACE_MANUAL));

	/* Refresh every control so the applied preset is visible immediately. */
	return true;
}

static void beauty_update_visibility(obs_properties_t *props, bool skin_detect, bool face_aware,
				     bool face_manual)
{
	const bool skin_or_face = skin_detect || face_aware;

	beauty_is_visible(props, S_SKIN_SENSITIVITY, skin_or_face);
	beauty_is_visible(props, S_MASK_FEATHER, skin_or_face);
	beauty_is_visible(props, S_MASK_CONTRAST, skin_or_face);
	beauty_is_visible(props, S_MASK_PREVIEW, skin_or_face);

	beauty_is_visible(props, S_TEMPORAL, face_aware);
	beauty_is_visible(props, S_FACE_ASSIST, face_aware && !face_manual);
	beauty_is_visible(props, S_TEETH, face_aware);
	beauty_is_visible(props, S_EYES, face_aware);
	beauty_is_visible(props, S_UNDER_EYE, face_aware);
	beauty_is_visible(props, S_ZONE_PREVIEW, face_aware);
	beauty_is_visible(props, S_FACE_MANUAL, face_aware);

	beauty_is_visible(props, S_FACE_CX, face_aware && face_manual);
	beauty_is_visible(props, S_FACE_CY, face_aware && face_manual);
	beauty_is_visible(props, S_FACE_W, face_aware && face_manual);
	beauty_is_visible(props, S_FACE_H, face_aware && face_manual);
}

static bool skin_detect_modified(obs_properties_t *props, obs_property_t *property,
				 obs_data_t *settings)
{
	const bool skin = obs_data_get_bool(settings, S_SKIN_DETECT);
	const bool face = obs_data_get_bool(settings, S_FACE_AWARE);
	const bool manual = obs_data_get_bool(settings, S_FACE_MANUAL);

	UNUSED_PARAMETER(property);

	beauty_set_status(obs_properties_get_param(props), NULL);
	beauty_mark_custom(settings);
	beauty_update_visibility(props, skin, face, manual);
	return true;
}

static bool face_aware_modified(obs_properties_t *props, obs_property_t *property,
				obs_data_t *settings)
{
	const bool skin = obs_data_get_bool(settings, S_SKIN_DETECT);
	const bool face = obs_data_get_bool(settings, S_FACE_AWARE);
	const bool manual = obs_data_get_bool(settings, S_FACE_MANUAL);

	UNUSED_PARAMETER(property);

	beauty_set_status(obs_properties_get_param(props), NULL);
	beauty_mark_custom(settings);
	beauty_update_visibility(props, skin, face, manual);
	return true;
}

static bool face_manual_modified(obs_properties_t *props, obs_property_t *property,
				 obs_data_t *settings)
{
	const bool skin = obs_data_get_bool(settings, S_SKIN_DETECT);
	const bool face = obs_data_get_bool(settings, S_FACE_AWARE);
	const bool manual = obs_data_get_bool(settings, S_FACE_MANUAL);

	UNUSED_PARAMETER(property);

	beauty_set_status(obs_properties_get_param(props), NULL);
	beauty_update_visibility(props, skin, face, manual);
	return true;
}

/*
 * OBS renders a property's description as the control label, so the labels
 * above are deliberately short.  The guidance lives in long_description,
 * which OBS shows as a hover tooltip / help icon.  Missing locale keys are
 * skipped instead of showing the raw key.
 */
static void add_tooltips(obs_properties_t *props)
{
	static const struct {
		const char *property;
		const char *key;
	} tips[] = {
		{"copy_diagnostics", "Tooltip.Diagnostics"},
		{S_PRESET, "Tooltip.Preset"},
		{S_PRESET_NAME, "Tooltip.PresetName"},
		{S_PRESET_EXPORT_PATH, "Tooltip.PresetExportPath"},
		{"preset_export", "Tooltip.PresetExport"},
		{S_PRESET_IMPORT_PATH, "Tooltip.PresetImportPath"},
		{S_PRESET_IMPORT_REPLACE, "Tooltip.PresetImportReplace"},
		{"preset_import", "Tooltip.PresetImport"},
		{"preset_check", "Tooltip.PresetCheck"},
		{S_AMOUNT, "Tooltip.Amount"},
		{S_RADIUS, "Tooltip.Radius"},
		{S_DETAIL, "Tooltip.Detail"},
		{S_SKIN_DETECT, "Tooltip.SkinDetect"},
		{S_SKIN_SENSITIVITY, "Tooltip.SkinSensitivity"},
		{S_MASK_FEATHER, "Tooltip.MaskFeather"},
		{S_MASK_CONTRAST, "Tooltip.MaskContrast"},
		{S_MASK_PREVIEW, "Tooltip.MaskPreview"},
		{S_BRIGHTNESS, "Tooltip.Brightness"},
		{S_WARMTH, "Tooltip.Warmth"},
		{S_SATURATION, "Tooltip.Saturation"},
		{S_ROSY, "Tooltip.Rosy"},
		{S_EVEN_TONE, "Tooltip.EvenTone"},
		{S_CLARITY, "Tooltip.Clarity"},
		{S_GLOW, "Tooltip.Glow"},
		{S_LIGHT_BALANCE, "Tooltip.LightBalance"},
		{S_FACE_AWARE, "Tooltip.FaceEnable"},
		{S_FACE_ASSIST, "Tooltip.FaceAssist"},
		{S_TEMPORAL, "Tooltip.Temporal"},
		{S_TEETH, "Tooltip.Teeth"},
		{S_EYES, "Tooltip.Eyes"},
		{S_UNDER_EYE, "Tooltip.UnderEye"},
		{S_ZONE_PREVIEW, "Tooltip.ZonePreview"},
		{S_FACE_MANUAL, "Tooltip.FaceManual"},
		{S_FACE_CX, "Tooltip.FaceCenterX"},
		{S_FACE_CY, "Tooltip.FaceCenterY"},
		{S_FACE_W, "Tooltip.FaceWidth"},
		{S_FACE_H, "Tooltip.FaceHeight"},
		{S_QUALITY, "Tooltip.Quality"},
		{S_STRENGTH, "Tooltip.Strength"},
		{S_SPLIT_VIEW, "Tooltip.SplitView"},
		{S_SPLIT_POSITION, "Tooltip.SplitPosition"},
		{S_SPLIT_LAYOUT, "Tooltip.SplitLayout"},
		{S_OPACITY, "Tooltip.Opacity"},
		{S_ANTI_BANDING, "Tooltip.AntiBanding"},
	};
	size_t i;

	for (i = 0; i < OBS_COUNTOF(tips); i++) {
		const char *text = obs_module_text(tips[i].key);
		obs_property_t *property;

		if (!text || strcmp(text, tips[i].key) == 0)
			continue;

		property = obs_properties_get(props, tips[i].property);
		if (property)
			obs_property_set_long_description(property, text);
	}
}

static obs_properties_t *beauty_properties(void *data)
{
	struct beauty_filter *filter = data;
	obs_properties_t *props = obs_properties_create_param(filter, NULL);
	obs_properties_t *group;
	obs_property_t *info;
	obs_property_t *p;

	if (filter && (filter->effect_failed || filter->resource_failed)) {
		info = obs_properties_add_text(props, S_ERROR_INFO, T_ERROR_INFO, OBS_TEXT_INFO);
		obs_property_text_set_info_type(info, OBS_TEXT_INFO_ERROR);
		obs_property_text_set_info_word_wrap(info, true);
	}

	info = obs_properties_add_text(props, S_HDR_INFO, T_HDR_INFO, OBS_TEXT_INFO);
	obs_property_text_set_info_type(info, OBS_TEXT_INFO_NORMAL);
	obs_property_text_set_info_word_wrap(info, true);

	/* --- Starting preset ------------------------------------------------- */
	p = obs_properties_add_list(props, S_PRESET, T_PRESET, OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(p, T_PRESET_CUSTOM, "custom");
	for (size_t i = 0; i < beauty_preset_count(); i++) {
		const struct beauty_preset *preset = beauty_preset_at(i);
		char locale_key[64];

		(void)snprintf(locale_key, sizeof(locale_key), "Preset.%s", preset->id);
		obs_property_list_add_string(p, obs_module_text(locale_key), preset->id);
	}
	for (size_t i = 0; i < beauty_custom_preset_count(); i++) {
		char name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
		char label[160];
		char value[sizeof(BEAUTY_CUSTOM_PREFIX) + BEAUTY_CUSTOM_PRESET_MAX_NAME];

		if (!beauty_custom_preset_name_at(i, name, sizeof(name)))
			continue;

		(void)snprintf(label, sizeof(label), T_PRESET_CUSTOM_ENTRY, name);
		(void)snprintf(value, sizeof(value), "%s%s", BEAUTY_CUSTOM_PREFIX, name);
		obs_property_list_add_string(p, label, value);
	}
	obs_property_set_modified_callback(p, preset_modified);

	obs_properties_add_text(props, S_PRESET_NAME, T_PRESET_NAME, OBS_TEXT_DEFAULT);
	obs_properties_add_button2(props, "preset_save", T_PRESET_SAVE, save_preset_clicked, NULL);
	obs_properties_add_button2(props, "preset_rename", T_PRESET_RENAME, rename_preset_clicked,
				   NULL);
	obs_properties_add_button2(props, "preset_duplicate", T_PRESET_DUPLICATE,
				   duplicate_preset_clicked, NULL);
	obs_properties_add_button2(props, "preset_delete", T_PRESET_DELETE, delete_preset_clicked,
				   NULL);
	obs_properties_add_button2(props, "preset_sort", T_PRESET_SORT, sort_presets_clicked, NULL);
	obs_properties_add_button2(props, "preset_reset", T_PRESET_RESET, reset_settings_clicked,
				   NULL);

	/* Preset files: one row per direction, because OBS path properties keep
	 * their own browse button and value. */
	{
		char *default_path = obs_module_config_path("obs-beauty-filter-presets.json");

		group = obs_properties_create();
		obs_properties_add_path(group, S_PRESET_EXPORT_PATH, T_PRESET_EXPORT_PATH,
					OBS_PATH_FILE_SAVE, "JSON (*.json)", default_path);
		obs_properties_add_button2(group, "preset_export", T_PRESET_EXPORT,
					   export_presets_clicked, NULL);
		obs_properties_add_path(group, S_PRESET_IMPORT_PATH, T_PRESET_IMPORT_PATH,
					OBS_PATH_FILE, "JSON (*.json)", default_path);
		obs_properties_add_bool(group, S_PRESET_IMPORT_REPLACE, T_PRESET_IMPORT_REPLACE);
		obs_properties_add_button2(group, "preset_check", T_PRESET_CHECK,
					   check_presets_clicked, NULL);
		obs_properties_add_button2(group, "preset_import", T_PRESET_IMPORT,
					   import_presets_clicked, NULL);
		obs_properties_add_group(props, "preset_files_group", T_GROUP_PRESET_FILES,
					 OBS_GROUP_NORMAL, group);
		bfree(default_path);
	}

	if (filter && filter->preset_status[0]) {
		info = obs_properties_add_text(props, "preset_status_info", filter->preset_status,
					       OBS_TEXT_INFO);
		obs_property_text_set_info_type(info, OBS_TEXT_INFO_NORMAL);
		obs_property_text_set_info_word_wrap(info, true);
	}

	/* --- Master intensity ------------------------------------------------ */
	/* Kept outside the groups: it scales every effect at once, so it is the
	 * quickest way to dial a saved preset up or down for one shot. */
	add_float_setting(props, S_STRENGTH, T_STRENGTH, 0.0, 1.0, 0.01);

	/* --- Skin smoothing ------------------------------------------------- */
	group = obs_properties_create();
	add_float_setting(group, S_AMOUNT, T_AMOUNT, 0.0, 1.0, 0.001);
	add_float_setting(group, S_RADIUS, T_RADIUS, 0.0, 24.0, 0.5);
	add_float_setting(group, S_DETAIL, T_DETAIL, 0.0, 1.0, 0.01);
	p = obs_properties_add_bool(group, S_SKIN_DETECT, T_SKIN_DETECT);
	obs_property_set_modified_callback(p, skin_detect_modified);
	add_float_setting(group, S_SKIN_SENSITIVITY, T_SKIN_SENSITIVITY, 0.0, 1.0, 0.01);
	add_float_setting(group, S_MASK_FEATHER, T_MASK_FEATHER, 0.0, 1.0, 0.01);
	add_float_setting(group, S_MASK_CONTRAST, T_MASK_CONTRAST, 0.0, 1.0, 0.01);
	add_bool_setting(group, S_MASK_PREVIEW, T_MASK_PREVIEW);
	obs_properties_add_button2(group, "reset_smoothing", T_RESET_GROUP, reset_group_clicked,
				   NULL);
	obs_properties_add_group(props, "smoothing_group", T_GROUP_SMOOTHING, OBS_GROUP_NORMAL,
				 group);

	/* --- Complexion ----------------------------------------------------- */
	group = obs_properties_create();
	add_float_setting(group, S_BRIGHTNESS, T_BRIGHTNESS, -50.0, 50.0, 1.0);
	add_float_setting(group, S_WARMTH, T_WARMTH, -50.0, 50.0, 1.0);
	add_float_setting(group, S_SATURATION, T_SATURATION, -50.0, 50.0, 1.0);
	add_float_setting(group, S_ROSY, T_ROSY, 0.0, 1.0, 0.01);
	add_float_setting(group, S_EVEN_TONE, T_EVEN_TONE, 0.0, 1.0, 0.01);
	obs_properties_add_button2(group, "reset_complexion", T_RESET_GROUP, reset_group_clicked,
				   NULL);
	obs_properties_add_group(props, "complexion_group", T_GROUP_COMPLEXION, OBS_GROUP_NORMAL,
				 group);

	/* --- Detail & light ------------------------------------------------- */
	group = obs_properties_create();
	add_float_setting(group, S_CLARITY, T_CLARITY, 0.0, 1.0, 0.01);
	add_float_setting(group, S_GLOW, T_GLOW, 0.0, 1.0, 0.01);
	add_float_setting(group, S_LIGHT_BALANCE, T_LIGHT_BALANCE, 0.0, 1.0, 0.01);
	obs_properties_add_button2(group, "reset_detail", T_RESET_GROUP, reset_group_clicked, NULL);
	obs_properties_add_group(props, "detail_group", T_GROUP_DETAIL, OBS_GROUP_NORMAL, group);

	/* --- Face & eyes ---------------------------------------------------- */
	group = obs_properties_create();
	p = obs_properties_add_bool(group, S_FACE_AWARE, T_FACE_AWARE);
	obs_property_set_modified_callback(p, face_aware_modified);
	p = obs_properties_add_bool(group, S_FACE_ASSIST, T_FACE_ASSIST);
	obs_property_set_modified_callback(p, face_aware_modified);
	add_float_setting(group, S_TEMPORAL, T_TEMPORAL, 0.0, 1.0, 0.01);
	add_float_setting(group, S_TEETH, T_TEETH, 0.0, 1.0, 0.01);
	add_float_setting(group, S_EYES, T_EYES, 0.0, 1.0, 0.01);
	add_float_setting(group, S_UNDER_EYE, T_UNDER_EYE, 0.0, 1.0, 0.01);
	add_bool_setting(group, S_ZONE_PREVIEW, T_ZONE_PREVIEW);
	p = obs_properties_add_bool(group, S_FACE_MANUAL, T_FACE_MANUAL);
	obs_property_set_modified_callback(p, face_manual_modified);
	add_float_setting(group, S_FACE_CX, T_FACE_CX, 0.0, 1.0, 0.005);
	add_float_setting(group, S_FACE_CY, T_FACE_CY, 0.0, 1.0, 0.005);
	add_float_setting(group, S_FACE_W, T_FACE_W, 0.05, 1.0, 0.005);
	add_float_setting(group, S_FACE_H, T_FACE_H, 0.05, 1.0, 0.005);
	obs_properties_add_button2(group, "reset_face", T_RESET_GROUP, reset_group_clicked, NULL);
	obs_properties_add_group(props, "face_group", T_GROUP_FACE, OBS_GROUP_NORMAL, group);

	/* --- Performance & preview ----------------------------------------- */
	group = obs_properties_create();
	p = obs_properties_add_list(group, S_QUALITY, T_QUALITY, OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(p, T_QUALITY_FAST, "fast");
	obs_property_list_add_string(p, T_QUALITY_BALANCED, "balanced");
	obs_property_list_add_string(p, T_QUALITY_HIGH, "high");
	obs_property_set_modified_callback(p, setting_modified);
	p = obs_properties_add_bool(group, S_SPLIT_VIEW, T_SPLIT_VIEW);
	obs_property_set_modified_callback(p, split_view_modified);
	p = obs_properties_add_list(group, S_SPLIT_LAYOUT, T_SPLIT_LAYOUT, OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(p, T_SPLIT_LEFT, "left");
	obs_property_list_add_string(p, T_SPLIT_RIGHT, "right");
	obs_property_list_add_string(p, T_SPLIT_TOP, "top");
	obs_property_list_add_string(p, T_SPLIT_BOTTOM, "bottom");
	obs_property_set_modified_callback(p, setting_modified);
	add_float_setting(group, S_SPLIT_POSITION, T_SPLIT_POSITION, 0.05, 0.95, 0.01);
	add_float_setting(group, S_OPACITY, T_OPACITY, 0.0, 1.0, 0.01);
	add_bool_setting(group, S_ANTI_BANDING, T_ANTI_BANDING);
	obs_properties_add_button2(group, "reset_advanced", T_RESET_GROUP, reset_group_clicked,
				   NULL);
	obs_properties_add_group(props, "advanced_group", T_GROUP_ADVANCED, OBS_GROUP_NORMAL,
				 group);

	/* --- Diagnostics ---------------------------------------------------- */
	group = obs_properties_create();
	obs_properties_add_button2(group, "refresh_stats", T_REFRESH_STATS, refresh_stats_clicked,
				   NULL);
	if (filter && filter->stats_valid) {
		beauty_format_stats(filter);
		info = obs_properties_add_text(group, "stats_info", filter->stats_status,
					       OBS_TEXT_INFO);
	} else {
		info = obs_properties_add_text(group, "stats_info", T_STATS_UNAVAILABLE,
					       OBS_TEXT_INFO);
	}
	obs_property_text_set_info_type(info, OBS_TEXT_INFO_NORMAL);
	obs_property_text_set_info_word_wrap(info, true);
	obs_properties_add_button2(group, "copy_diagnostics", T_DIAGNOSTICS, diagnostics_clicked,
				   NULL);
	if (filter && filter->diagnostics_status[0]) {
		info = obs_properties_add_text(group, "diagnostics_status_info",
					       filter->diagnostics_status, OBS_TEXT_INFO);
		obs_property_text_set_info_type(info, OBS_TEXT_INFO_NORMAL);
		obs_property_text_set_info_word_wrap(info, true);
	}
	obs_properties_add_group(props, "diagnostics_group", T_GROUP_DIAGNOSTICS, OBS_GROUP_NORMAL,
				 group);

	/* Keep dependent controls consistent with the stored setting. */
	beauty_update_visibility(props, filter ? filter->skin_detect : true,
				 filter ? filter->face_aware : true,
				 filter ? filter->face_manual : false);
	beauty_is_visible(props, S_SPLIT_POSITION, filter ? filter->split_view : false);
	beauty_is_visible(props, S_SPLIT_LAYOUT, filter ? filter->split_view : false);

	/* Same identity as the log line, for when the user cannot find the log. */
	{
		char build_info[96];

		(void)snprintf(build_info, sizeof(build_info),
			       "obs-beauty-filter %s · GPL-2.0-or-later", BEAUTY_VERSION);
		obs_properties_add_text(props, "build_info", build_info, OBS_TEXT_INFO);
	}

	add_tooltips(props);

	return props;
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

	/* Face assist is optional and self-contained.  Starting the worker even
	 * while the setting is off costs one idle thread; it keeps the property
	 * usable the moment the box is ticked. */
	filter->detector = beauty_face_detector_create();
	if (!filter->detector) {
		blog(LOG_INFO, "[obs-beauty-filter] face assist is unavailable on this CPU/build; "
			       "the heuristic face box stays active");
	}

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
