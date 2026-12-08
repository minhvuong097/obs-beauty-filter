/*
 * OBS Beauty Filter - properties page
 *
 * Property widgets, tooltips, preset/custom-preset buttons and the status line.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-filter-internal.h"

#include <stdio.h>
#include <string.h>

#ifndef BEAUTY_VERSION
#define BEAUTY_VERSION "dev"
#endif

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
	struct beauty_diagnostics diagnostics;
	char report[BEAUTY_DIAGNOSTICS_MAX];
	char path[BEAUTY_DIAGNOSTICS_PATH_MAX];
	size_t length;

	UNUSED_PARAMETER(property);

	if (!filter)
		return false;

	beauty_diagnostics_collect(&diagnostics, filter->context);
	beauty_diagnostics_set_gpu_timing(
		&diagnostics, filter->gpu_timing_enabled,
		beauty_gpu_timing_valid(&filter->gpu_timing, BEAUTY_GPU_PHASE_TOTAL),
		(double)beauty_gpu_timing_average(&filter->gpu_timing, BEAUTY_GPU_PHASE_TOTAL),
		(unsigned)beauty_gpu_timing_samples(&filter->gpu_timing, BEAUTY_GPU_PHASE_TOTAL));
	length = beauty_diagnostics_format(report, sizeof(report), &diagnostics);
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
	char body[BEAUTY_STATS_BODY_MAX];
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
		(void)snprintf(body, sizeof(body), T_STATS_FORMAT,
			       100.0 * (double)filter->stats_skin_coverage, face,
			       filter->auto_gain_valid ? (double)filter->auto_gain : 1.0,
			       (double)filter->stats_frame_luma);
	else
		(void)snprintf(body, sizeof(body), T_STATS_FORMAT_NO_SKIN, face,
			       filter->auto_gain_valid ? (double)filter->auto_gain : 1.0,
			       (double)filter->stats_frame_luma);

	/* The GPU readout is optional, so it is appended only when the user asked
	 * for it.  "measuring" covers the interval before the first sample has
	 * been submitted and read back. */
	if (filter->gpu_timing_enabled) {
		char gpu[BEAUTY_STATS_GPU_MAX];

		if (beauty_gpu_timing_valid(&filter->gpu_timing, BEAUTY_GPU_PHASE_TOTAL)) {
			const double total = (double)beauty_gpu_timing_average(
				&filter->gpu_timing, BEAUTY_GPU_PHASE_TOTAL);

			if (beauty_gpu_timing_valid(&filter->gpu_timing, BEAUTY_GPU_PHASE_MASK) &&
			    beauty_gpu_timing_valid(&filter->gpu_timing, BEAUTY_GPU_PHASE_BASE) &&
			    beauty_gpu_timing_valid(&filter->gpu_timing, BEAUTY_GPU_PHASE_FINAL)) {
				(void)snprintf(
					gpu, sizeof(gpu), T_STATS_GPU_PHASES, total,
					(double)beauty_gpu_timing_average(&filter->gpu_timing,
									  BEAUTY_GPU_PHASE_MASK),
					(double)beauty_gpu_timing_average(&filter->gpu_timing,
									  BEAUTY_GPU_PHASE_BASE),
					(double)beauty_gpu_timing_average(&filter->gpu_timing,
									  BEAUTY_GPU_PHASE_FINAL));
			} else {
				(void)snprintf(gpu, sizeof(gpu), T_STATS_GPU, total);
			}
		} else {
			(void)snprintf(gpu, sizeof(gpu), "%s", T_STATS_GPU_PENDING);
		}

		(void)snprintf(filter->stats_status, sizeof(filter->stats_status), "%s%s", body,
			       gpu);
	} else {
		(void)snprintf(filter->stats_status, sizeof(filter->stats_status), "%s", body);
	}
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

/* Toggling a diagnostic must not mark the active preset as custom.  Rebuilding
 * the page is safe here (unlike a slider drag) and immediately shows the
 * "measuring" placeholder. */
static bool gpu_timing_modified(obs_properties_t *props, obs_property_t *property,
				obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	UNUSED_PARAMETER(settings);

	beauty_set_status(obs_properties_get_param(props), NULL);
	return true;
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

static const struct reset_key reset_color[] = {
	{S_VIBRANCE, RESET_DOUBLE},
	{S_TINT, RESET_DOUBLE},
	{S_CONTRAST, RESET_DOUBLE},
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
	{"reset_color", reset_color, OBS_COUNTOF(reset_color)},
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
		{S_VIBRANCE, "Tooltip.Vibrance"},
		{S_TINT, "Tooltip.Tint"},
		{S_CONTRAST, "Tooltip.Contrast"},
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
		{S_GPU_TIMING, "Tooltip.GpuTiming"},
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

obs_properties_t *beauty_properties(void *data)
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

	/* --- Color ---------------------------------------------------------- */
	group = obs_properties_create();
	add_float_setting(group, S_VIBRANCE, T_VIBRANCE, -50.0, 50.0, 1.0);
	add_float_setting(group, S_TINT, T_TINT, -50.0, 50.0, 1.0);
	add_float_setting(group, S_CONTRAST, T_CONTRAST, -50.0, 50.0, 1.0);
	obs_properties_add_button2(group, "reset_color", T_RESET_GROUP, reset_group_clicked, NULL);
	obs_properties_add_group(props, "color_group", T_GROUP_COLOR, OBS_GROUP_NORMAL, group);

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
	p = obs_properties_add_bool(group, S_GPU_TIMING, T_GPU_TIMING);
	obs_property_set_modified_callback(p, gpu_timing_modified);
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
