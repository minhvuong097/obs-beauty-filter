/*
 * OBS Beauty Filter - internal shared declarations
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "beauty-custom-presets.h"
#include "beauty-diagnostics.h"
#include "beauty-presets.h"
#include "beauty-settings.h"
#include "beauty-timing.h"
#include "face-detect.h"
#include "face-region.h"

#include <graphics/graphics.h>
#include <obs-module.h>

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

#define T_GROUP_COLOR           obs_module_text("Group.Color")
#define T_VIBRANCE              obs_module_text("Color.Vibrance")
#define T_TINT                  obs_module_text("Color.Tint")
#define T_CONTRAST              obs_module_text("Color.Contrast")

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
#define T_STATS_GPU             obs_module_text("Diagnostics.StatsGpu")
#define T_STATS_GPU_PHASES      obs_module_text("Diagnostics.StatsGpuPhases")
#define T_STATS_GPU_PENDING     obs_module_text("Diagnostics.StatsGpuPending")
#define T_GPU_TIMING            obs_module_text("Diagnostics.GpuTiming")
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
/* The tuning readout is a body string followed by an optional GPU string.
 * Keep room for both plus their terminators so a long translation cannot
 * truncate the GPU figures at the end. */
#define BEAUTY_STATS_BODY_MAX 192
#define BEAUTY_STATS_GPU_MAX 128
#define FACE_GRID_WIDTH 64
#define FACE_GRID_MAX_HEIGHT 64

enum beauty_quality {
	BEAUTY_QUALITY_FAST,
	BEAUTY_QUALITY_BALANCED,
	BEAUTY_QUALITY_HIGH,
};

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
	gs_eparam_t *p_vibrance;
	gs_eparam_t *p_tint;
	gs_eparam_t *p_contrast;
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

	/* Optional diagnostics: one deferred timestamp query per
	 * BEAUTY_GPU_TIMING_INTERVAL rendered frames. */
	struct beauty_gpu_timing gpu_timing;

	/* Face assist readback: a small RGBA copy of the frame that the
	 * detector thread turns into BGR.  Kept separate from the 64x64 mask
	 * analysis because the CNN needs more pixels. */
	gs_texrender_t *detect_texrender;
	gs_stagesurf_t *detect_stage;
	struct beauty_face_detector *detector;
	/* Set when the CPU/build cannot run the detector; do not retry. */
	bool detector_unavailable;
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
	float vibrance;
	float tint;
	float contrast;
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
	bool gpu_timing_enabled;
	bool gpu_timing_failed_logged;
	/* Set by beauty_update() on the UI thread and consumed by the render
	 * thread, which owns the timing state. */
	volatile bool gpu_timing_reset_requested;
	uint32_t gpu_timing_width;
	uint32_t gpu_timing_height;

	char preset_status[512];
	char diagnostics_status[BEAUTY_DIAGNOSTICS_PATH_MAX + 192];
	char stats_status[BEAUTY_STATS_BODY_MAX + BEAUTY_STATS_GPU_MAX];
};

/* Implemented in beauty-analysis.c and called from the render path. */
void beauty_consume_analysis(struct beauty_filter *filter);
void beauty_analyse_mask(struct beauty_filter *filter, gs_texture_t *mask_tex);
void beauty_analyse_face(struct beauty_filter *filter, gs_texture_t *src_tex, float hdr_scale);
void beauty_consume_detect(struct beauty_filter *filter);

/* Implemented in beauty-render.c and registered by beauty_filter_info. */
void beauty_render(void *data, gs_effect_t *unused);

/* Implemented in beauty-filter.c and called from the render unit. */
bool beauty_ensure_resources(struct beauty_filter *filter, uint32_t width, uint32_t height,
			     enum gs_color_space space);

/* Implemented in beauty-filter.c and called from the analysis unit. */
void beauty_draw_technique(struct beauty_filter *filter, const char *name, uint32_t width,
			   uint32_t height, gs_texture_t *draw_tex);

/* Implemented in beauty-properties.c and registered by beauty_filter_info. */
obs_properties_t *beauty_properties(void *data);

/* Implemented in beauty-properties-presets.c and called from beauty-properties.c. */
void beauty_properties_add_preset_buttons(obs_properties_t *props);
void beauty_properties_add_preset_files(obs_properties_t *props);
