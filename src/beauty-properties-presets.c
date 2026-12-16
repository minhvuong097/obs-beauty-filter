/*
 * OBS Beauty Filter - preset UI callbacks
 *
 * Custom-preset save, delete, rename, duplicate, sort, export, check and
 * import button handlers.  The registration order lives in
 * beauty-properties.c through the two functions below.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-filter-internal.h"
#include "beauty-properties-internal.h"

#include <stdio.h>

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

void beauty_properties_add_preset_buttons(obs_properties_t *props)
{
	obs_properties_add_text(props, S_PRESET_NAME, T_PRESET_NAME, OBS_TEXT_DEFAULT);
	obs_properties_add_button2(props, "preset_save", T_PRESET_SAVE, save_preset_clicked, NULL);
	obs_properties_add_button2(props, "preset_rename", T_PRESET_RENAME, rename_preset_clicked,
				   NULL);
	obs_properties_add_button2(props, "preset_duplicate", T_PRESET_DUPLICATE,
				   duplicate_preset_clicked, NULL);
	obs_properties_add_button2(props, "preset_delete", T_PRESET_DELETE, delete_preset_clicked,
				   NULL);
	obs_properties_add_button2(props, "preset_sort", T_PRESET_SORT, sort_presets_clicked, NULL);
}

void beauty_properties_add_preset_files(obs_properties_t *props)
{
	/* Preset files: one row per direction, because OBS path properties keep
	 * their own browse button and value. */
	{
		obs_properties_t *group;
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
}
