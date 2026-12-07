/*
 * OBS Beauty Filter - user-defined preset persistence
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-custom-presets.h"
#include "beauty-presets.h"
#include "beauty-settings.h"

#include <obs-module.h>

#include <util/bmem.h>
#include <util/platform.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * The file is intentionally small and human-editable:
 *
 * {
 *   "version": 2,
 *   "presets": [
 *     { "name": "My Look", "amount": 0.35, ... }
 *   ]
 * }
 *
 * Version 2 adds light_balance, even_tone and under_eye.  Version 1 files
 * still load: missing keys fall back to the built-in Default preset.
 */
#define BEAUTY_CUSTOM_SCHEMA_VERSION 2

/* Presets saved before 1.15.0 have no Color keys.  Their original look is
 * neutral (Vibrance 0, Tint 0, Contrast 0), not the newer Default values, so
 * a missing key must not inherit Default here or an old preset would change
 * appearance after upgrading. */
#define LEGACY_COLOR_VALUE 0.0

static obs_data_array_t *custom_array;
static bool custom_loaded;

static bool names_equal_ci(const char *a, const char *b)
{
	if (!a || !b)
		return false;

	while (*a && *b) {
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return false;
		a++;
		b++;
	}

	return *a == *b;
}

static char *custom_path(void)
{
	const char *override = getenv("OBS_BEAUTY_CUSTOM_PRESET_PATH");

	if (override && *override)
		return bstrdup(override);

#ifdef BEAUTY_CUSTOM_PRESETS_NO_MODULE_PATH
	/* Unit tests set the environment override above.  Do not reference
	 * obs_current_module() here: it is supplied by OBS_DECLARE_MODULE(),
	 * which standalone test binaries do not have. */
	return NULL;
#else
	char *path;
	char *slash;
	char *backslash;

	path = obs_module_config_path("custom-presets.json");
	if (!path)
		return NULL;

	/* Make sure <module-config>/ exists before the first save. */
	slash = strrchr(path, '/');
	backslash = strrchr(path, '\\');
	if (!slash || (backslash && backslash > slash))
		slash = backslash;
	if (slash) {
		*slash = '\0';
		os_mkdirs(path);
		*slash = '/';
	}

	return path;
#endif
}

/* os_mkdirs() creates the whole chain, but it needs the directory part on its
 * own.  Export targets are user-chosen, so they may not exist yet. */
static void ensure_parent_dir(const char *path)
{
	char *copy = bstrdup(path);
	char *slash;
	char *backslash;

	if (!copy)
		return;

	slash = strrchr(copy, '/');
	backslash = strrchr(copy, '\\');
	if (backslash && (!slash || backslash > slash))
		slash = backslash;

	if (slash && slash != copy) {
		*slash = '\0';
		(void)os_mkdirs(copy);
	}

	bfree(copy);
}

void beauty_custom_presets_reload(void)
{
	if (custom_array)
		obs_data_array_release(custom_array);
	custom_array = NULL;
	custom_loaded = false;
}

static obs_data_array_t *custom_array_get(void)
{
	char *path;
	obs_data_t *root;

	if (custom_loaded)
		return custom_array;

	custom_loaded = true;
	custom_array = obs_data_array_create();

	path = custom_path();
	if (!path)
		return custom_array;

	const bool existed = os_file_exists(path);

	root = obs_data_create_from_json_file_safe(path, "bak");
	if (!root && existed)
		blog(LOG_WARNING,
		     "[obs-beauty-filter] Could not read custom presets from '%s'; "
		     "using an empty list",
		     path);
	bfree(path);
	if (!root)
		return custom_array;

	const long long version = obs_data_get_int(root, "version");
	if (version > BEAUTY_CUSTOM_SCHEMA_VERSION)
		blog(LOG_WARNING,
		     "[obs-beauty-filter] Custom preset file uses schema %lld, but this "
		     "build understands %d; unknown keys are ignored",
		     version, BEAUTY_CUSTOM_SCHEMA_VERSION);

	obs_data_array_t *loaded = obs_data_get_array(root, "presets");
	if (loaded) {
		obs_data_array_release(custom_array);
		custom_array = loaded;
	}
	obs_data_release(root);

	return custom_array;
}

static bool custom_write(void)
{
	char *path = custom_path();
	obs_data_t *root;
	bool ok;

	if (!path)
		return false;

	root = obs_data_create();
	obs_data_set_int(root, "version", BEAUTY_CUSTOM_SCHEMA_VERSION);
	obs_data_set_array(root, "presets", custom_array_get());
	ok = obs_data_save_json_safe(root, path, "tmp", "bak");
	if (!ok)
		blog(LOG_WARNING, "[obs-beauty-filter] Could not write custom presets to '%s'",
		     path);
	obs_data_release(root);
	bfree(path);

	return ok;
}

bool beauty_custom_preset_name_normalise(const char *name, char *out, size_t out_size)
{
	const char *start;
	const char *end;
	size_t length;
	const char *p;

	if (!name || !out || out_size < 2)
		return false;

	start = name;
	while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n')
		start++;

	end = start + strlen(start);
	while (end > start) {
		const char last = end[-1];
		if (last != ' ' && last != '\t' && last != '\r' && last != '\n')
			break;
		end--;
	}

	length = (size_t)(end - start);
	if (length == 0 || length >= out_size || length > BEAUTY_CUSTOM_PRESET_MAX_NAME)
		return false;

	for (p = start; p < end; p++) {
		if ((unsigned char)*p < 0x20)
			return false;
	}

	memcpy(out, start, length);
	out[length] = '\0';

	if (names_equal_ci(out, "custom"))
		return false;

	for (size_t i = 0; i < beauty_preset_count(); i++) {
		const struct beauty_preset *preset = beauty_preset_at(i);

		if (preset && names_equal_ci(out, preset->id))
			return false;
	}

	return true;
}

static bool array_find_index(obs_data_array_t *array, const char *name, size_t *index)
{
	const size_t count = obs_data_array_count(array);
	size_t i;

	for (i = 0; i < count; i++) {
		obs_data_t *item = obs_data_array_item(array, i);
		const bool match = item && names_equal_ci(obs_data_get_string(item, "name"), name);
		if (item)
			obs_data_release(item);
		if (match) {
			if (index)
				*index = i;
			return true;
		}
	}

	return false;
}

static bool custom_find_index(const char *name, size_t *index)
{
	return array_find_index(custom_array_get(), name, index);
}

size_t beauty_custom_preset_count(void)
{
	return obs_data_array_count(custom_array_get());
}

bool beauty_custom_preset_name_at(size_t index, char *out, size_t out_size)
{
	obs_data_array_t *array = custom_array_get();
	obs_data_t *item;
	const char *name;

	if (!out || out_size == 0 || index >= obs_data_array_count(array))
		return false;

	item = obs_data_array_item(array, index);
	if (!item)
		return false;

	name = obs_data_get_string(item, "name");
	if (!name || !*name || strlen(name) >= out_size) {
		obs_data_release(item);
		return false;
	}

	const size_t length = strlen(name);
	memcpy(out, name, length + 1);
	obs_data_release(item);
	return true;
}

bool beauty_custom_preset_exists(const char *name)
{
	char clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];

	if (!beauty_custom_preset_name_normalise(name, clean, sizeof(clean)))
		return false;

	return custom_find_index(clean, NULL);
}

static obs_data_t *settings_to_item(const char *name, obs_data_t *settings)
{
	obs_data_t *item = obs_data_create();

	obs_data_set_string(item, "name", name);

	obs_data_set_double(item, S_AMOUNT, obs_data_get_double(settings, S_AMOUNT));
	obs_data_set_double(item, S_RADIUS, obs_data_get_double(settings, S_RADIUS));
	obs_data_set_double(item, S_DETAIL, obs_data_get_double(settings, S_DETAIL));
	obs_data_set_bool(item, S_SKIN_DETECT, obs_data_get_bool(settings, S_SKIN_DETECT));
	obs_data_set_double(item, S_SKIN_SENSITIVITY,
			    obs_data_get_double(settings, S_SKIN_SENSITIVITY));
	obs_data_set_double(item, S_MASK_FEATHER, obs_data_get_double(settings, S_MASK_FEATHER));
	obs_data_set_double(item, S_MASK_CONTRAST, obs_data_get_double(settings, S_MASK_CONTRAST));
	obs_data_set_double(item, S_BRIGHTNESS, obs_data_get_double(settings, S_BRIGHTNESS));
	obs_data_set_double(item, S_WARMTH, obs_data_get_double(settings, S_WARMTH));
	obs_data_set_double(item, S_SATURATION, obs_data_get_double(settings, S_SATURATION));
	obs_data_set_double(item, S_VIBRANCE, obs_data_get_double(settings, S_VIBRANCE));
	obs_data_set_double(item, S_TINT, obs_data_get_double(settings, S_TINT));
	obs_data_set_double(item, S_CONTRAST, obs_data_get_double(settings, S_CONTRAST));
	obs_data_set_double(item, S_ROSY, obs_data_get_double(settings, S_ROSY));
	obs_data_set_double(item, S_CLARITY, obs_data_get_double(settings, S_CLARITY));
	obs_data_set_double(item, S_GLOW, obs_data_get_double(settings, S_GLOW));
	obs_data_set_double(item, S_LIGHT_BALANCE, obs_data_get_double(settings, S_LIGHT_BALANCE));
	obs_data_set_double(item, S_EVEN_TONE, obs_data_get_double(settings, S_EVEN_TONE));
	obs_data_set_bool(item, S_FACE_AWARE, obs_data_get_bool(settings, S_FACE_AWARE));
	obs_data_set_double(item, S_TEMPORAL, obs_data_get_double(settings, S_TEMPORAL));
	obs_data_set_double(item, S_TEETH, obs_data_get_double(settings, S_TEETH));
	obs_data_set_double(item, S_EYES, obs_data_get_double(settings, S_EYES));
	obs_data_set_double(item, S_UNDER_EYE, obs_data_get_double(settings, S_UNDER_EYE));
	obs_data_set_string(item, S_QUALITY, obs_data_get_string(settings, S_QUALITY));
	obs_data_set_bool(item, S_ANTI_BANDING, obs_data_get_bool(settings, S_ANTI_BANDING));

	return item;
}

bool beauty_custom_preset_save(const char *name, obs_data_t *settings)
{
	char clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	obs_data_array_t *array;
	obs_data_t *item;
	size_t index;

	if (!settings || !beauty_custom_preset_name_normalise(name, clean, sizeof(clean)))
		return false;

	array = custom_array_get();
	item = settings_to_item(clean, settings);

	if (custom_find_index(clean, &index))
		obs_data_array_erase(array, index);
	obs_data_array_push_back(array, item);
	obs_data_release(item);

	if (!custom_write()) {
		/* The in-memory list no longer matches the file. */
		beauty_custom_presets_reload();
		return false;
	}

	return true;
}

static double item_double(obs_data_t *item, const char *key, double fallback)
{
	return obs_data_has_user_value(item, key) ? obs_data_get_double(item, key) : fallback;
}

static bool item_bool(obs_data_t *item, const char *key, bool fallback)
{
	return obs_data_has_user_value(item, key) ? obs_data_get_bool(item, key) : fallback;
}

static const char *item_string(obs_data_t *item, const char *key, const char *fallback)
{
	const char *value;

	if (!obs_data_has_user_value(item, key))
		return fallback;

	value = obs_data_get_string(item, key);
	return value && *value ? value : fallback;
}

bool beauty_custom_preset_apply(obs_data_t *settings, const char *name)
{
	char clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	const struct beauty_preset *fallback = beauty_preset_find("default");
	obs_data_array_t *array;
	obs_data_t *item;
	size_t index;

	if (!settings || !fallback ||
	    !beauty_custom_preset_name_normalise(name, clean, sizeof(clean)))
		return false;

	array = custom_array_get();
	if (!custom_find_index(clean, &index))
		return false;

	item = obs_data_array_item(array, index);
	if (!item)
		return false;

	obs_data_set_double(settings, S_AMOUNT, item_double(item, S_AMOUNT, fallback->amount));
	obs_data_set_double(settings, S_RADIUS, item_double(item, S_RADIUS, fallback->radius));
	obs_data_set_double(settings, S_DETAIL, item_double(item, S_DETAIL, fallback->detail));
	obs_data_set_bool(settings, S_SKIN_DETECT, item_bool(item, S_SKIN_DETECT, true));
	obs_data_set_double(settings, S_SKIN_SENSITIVITY,
			    item_double(item, S_SKIN_SENSITIVITY, fallback->skin_sensitivity));
	obs_data_set_double(settings, S_MASK_FEATHER, item_double(item, S_MASK_FEATHER, 0.0));
	obs_data_set_double(settings, S_MASK_CONTRAST, item_double(item, S_MASK_CONTRAST, 0.0));
	obs_data_set_double(settings, S_BRIGHTNESS,
			    item_double(item, S_BRIGHTNESS, fallback->brightness));
	obs_data_set_double(settings, S_WARMTH, item_double(item, S_WARMTH, fallback->warmth));
	obs_data_set_double(settings, S_SATURATION,
			    item_double(item, S_SATURATION, fallback->saturation));
	obs_data_set_double(settings, S_VIBRANCE,
			    item_double(item, S_VIBRANCE, LEGACY_COLOR_VALUE));
	obs_data_set_double(settings, S_TINT, item_double(item, S_TINT, LEGACY_COLOR_VALUE));
	obs_data_set_double(settings, S_CONTRAST,
			    item_double(item, S_CONTRAST, LEGACY_COLOR_VALUE));
	obs_data_set_double(settings, S_ROSY, item_double(item, S_ROSY, fallback->rosy));
	obs_data_set_double(settings, S_CLARITY, item_double(item, S_CLARITY, fallback->clarity));
	obs_data_set_double(settings, S_GLOW, item_double(item, S_GLOW, fallback->glow));
	obs_data_set_double(settings, S_LIGHT_BALANCE,
			    item_double(item, S_LIGHT_BALANCE, fallback->light_balance));
	obs_data_set_double(settings, S_EVEN_TONE,
			    item_double(item, S_EVEN_TONE, fallback->even_tone));
	obs_data_set_bool(settings, S_FACE_AWARE, item_bool(item, S_FACE_AWARE, true));
	obs_data_set_double(settings, S_TEMPORAL,
			    item_double(item, S_TEMPORAL, fallback->temporal));
	obs_data_set_double(settings, S_TEETH, item_double(item, S_TEETH, fallback->teeth));
	obs_data_set_double(settings, S_EYES, item_double(item, S_EYES, fallback->eyes));
	obs_data_set_double(settings, S_UNDER_EYE,
			    item_double(item, S_UNDER_EYE, fallback->under_eye));
	obs_data_set_string(settings, S_QUALITY, item_string(item, S_QUALITY, fallback->quality));
	obs_data_set_bool(settings, S_ANTI_BANDING,
			  item_bool(item, S_ANTI_BANDING, fallback->anti_banding));

	obs_data_release(item);
	return true;
}

bool beauty_custom_preset_delete(const char *name)
{
	char clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	size_t index;

	if (!beauty_custom_preset_name_normalise(name, clean, sizeof(clean)))
		return false;

	if (!custom_find_index(clean, &index))
		return false;

	obs_data_array_erase(custom_array_get(), index);
	if (!custom_write()) {
		beauty_custom_presets_reload();
		return false;
	}

	return true;
}

bool beauty_custom_preset_index_of(const char *name, size_t *index)
{
	char clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];

	if (!index || !beauty_custom_preset_name_normalise(name, clean, sizeof(clean)))
		return false;

	return custom_find_index(clean, index);
}

static int compare_names_ci(const char *a, const char *b)
{
	while (*a && *b) {
		const int ca = tolower((unsigned char)*a);
		const int cb = tolower((unsigned char)*b);

		if (ca != cb)
			return ca - cb;
		a++;
		b++;
	}

	return (unsigned char)*a - (unsigned char)*b;
}

static int compare_preset_items(const void *left, const void *right)
{
	obs_data_t *const *a = (obs_data_t *const *)left;
	obs_data_t *const *b = (obs_data_t *const *)right;
	const char *name_a = *a ? obs_data_get_string(*a, "name") : NULL;
	const char *name_b = *b ? obs_data_get_string(*b, "name") : NULL;

	return compare_names_ci(name_a ? name_a : "", name_b ? name_b : "");
}

enum beauty_custom_preset_result beauty_custom_preset_rename(const char *old_name,
							     const char *new_name)
{
	char old_clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	char new_clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	obs_data_array_t *array;
	obs_data_t *item;
	size_t index;

	if (!beauty_custom_preset_name_normalise(old_name, old_clean, sizeof(old_clean)) ||
	    !beauty_custom_preset_name_normalise(new_name, new_clean, sizeof(new_clean)))
		return BEAUTY_CUSTOM_PRESET_INVALID_NAME;

	if (!custom_find_index(old_clean, &index))
		return BEAUTY_CUSTOM_PRESET_NOT_FOUND;

	if (!names_equal_ci(old_clean, new_clean) && custom_find_index(new_clean, NULL))
		return BEAUTY_CUSTOM_PRESET_NAME_EXISTS;

	array = custom_array_get();
	item = obs_data_array_item(array, index);
	if (!item)
		return BEAUTY_CUSTOM_PRESET_NOT_FOUND;

	obs_data_set_string(item, "name", new_clean);
	obs_data_release(item);

	if (!custom_write()) {
		beauty_custom_presets_reload();
		return BEAUTY_CUSTOM_PRESET_WRITE_FAILED;
	}

	return BEAUTY_CUSTOM_PRESET_OK;
}

enum beauty_custom_preset_result beauty_custom_preset_duplicate(const char *source_name,
								const char *new_name)
{
	char source_clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	char new_clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	obs_data_array_t *array;
	obs_data_t *source_item;
	obs_data_t *copy;
	size_t index;
	const char *json;

	if (!beauty_custom_preset_name_normalise(source_name, source_clean, sizeof(source_clean)) ||
	    !beauty_custom_preset_name_normalise(new_name, new_clean, sizeof(new_clean)))
		return BEAUTY_CUSTOM_PRESET_INVALID_NAME;

	if (!custom_find_index(source_clean, &index))
		return BEAUTY_CUSTOM_PRESET_NOT_FOUND;

	if (custom_find_index(new_clean, NULL))
		return BEAUTY_CUSTOM_PRESET_NAME_EXISTS;

	array = custom_array_get();
	source_item = obs_data_array_item(array, index);
	if (!source_item)
		return BEAUTY_CUSTOM_PRESET_NOT_FOUND;

	json = obs_data_get_json(source_item);
	copy = json ? obs_data_create_from_json(json) : NULL;
	obs_data_release(source_item);
	if (!copy)
		return BEAUTY_CUSTOM_PRESET_WRITE_FAILED;

	obs_data_set_string(copy, "name", new_clean);
	obs_data_array_push_back(array, copy);
	obs_data_release(copy);

	if (!custom_write()) {
		beauty_custom_presets_reload();
		return BEAUTY_CUSTOM_PRESET_WRITE_FAILED;
	}

	return BEAUTY_CUSTOM_PRESET_OK;
}

bool beauty_custom_presets_sort(void)
{
	obs_data_array_t *array = custom_array_get();
	const size_t count = obs_data_array_count(array);
	obs_data_array_t *sorted;
	obs_data_t **items;
	size_t i;

	if (count < 2)
		return true;

	items = (obs_data_t **)bmalloc(count * sizeof(*items));
	if (!items)
		return false;

	for (i = 0; i < count; i++) {
		items[i] = obs_data_array_item(array, i);
		if (!items[i]) {
			while (i > 0)
				obs_data_release(items[--i]);
			bfree((void *)items);
			return false;
		}
	}

	qsort((void *)items, count, sizeof(*items), compare_preset_items);

	sorted = obs_data_array_create();
	for (i = 0; i < count; i++) {
		obs_data_array_push_back(sorted, items[i]);
		obs_data_release(items[i]);
	}
	bfree((void *)items);

	if (custom_array)
		obs_data_array_release(custom_array);
	custom_array = sorted;
	custom_loaded = true;

	if (!custom_write()) {
		beauty_custom_presets_reload();
		return false;
	}

	return true;
}

bool beauty_custom_presets_export(const char *path)
{
	obs_data_t *root;
	bool ok;

	if (!path || !*path)
		return false;

	ensure_parent_dir(path);

	root = obs_data_create();
	obs_data_set_int(root, "version", BEAUTY_CUSTOM_SCHEMA_VERSION);
	obs_data_set_array(root, "presets", custom_array_get());
	ok = obs_data_save_json_safe(root, path, "tmp", "bak");
	if (!ok)
		blog(LOG_WARNING, "[obs-beauty-filter] Could not export presets to '%s'", path);
	obs_data_release(root);

	return ok;
}

size_t beauty_custom_presets_import(const char *path, size_t *skipped, bool *write_failed,
				    bool replace)
{
	obs_data_t *root;
	obs_data_array_t *loaded;
	obs_data_array_t *target;
	size_t count;
	size_t imported = 0;
	size_t bad = 0;

	if (skipped)
		*skipped = 0;
	if (write_failed)
		*write_failed = false;
	if (!path || !*path)
		return 0;

	root = obs_data_create_from_json_file_safe(path, "bak");
	if (!root) {
		blog(LOG_WARNING, "[obs-beauty-filter] Could not read presets from '%s'", path);
		return 0;
	}

	const long long version = obs_data_get_int(root, "version");
	if (version > BEAUTY_CUSTOM_SCHEMA_VERSION)
		blog(LOG_WARNING,
		     "[obs-beauty-filter] Imported preset file uses schema %lld, but this "
		     "build understands %d; unknown keys are ignored",
		     version, BEAUTY_CUSTOM_SCHEMA_VERSION);

	loaded = obs_data_get_array(root, "presets");
	if (!loaded) {
		obs_data_release(root);
		return 0;
	}

	count = obs_data_array_count(loaded);
	if (count > BEAUTY_CUSTOM_PRESET_IMPORT_MAX) {
		bad = count - BEAUTY_CUSTOM_PRESET_IMPORT_MAX;
		count = BEAUTY_CUSTOM_PRESET_IMPORT_MAX;
	}

	target = replace ? obs_data_array_create() : custom_array_get();
	for (size_t i = 0; i < count; i++) {
		obs_data_t *item = obs_data_array_item(loaded, i);
		const char *name = item ? obs_data_get_string(item, "name") : NULL;
		char clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
		size_t index;

		if (!item || !beauty_custom_preset_name_normalise(name, clean, sizeof(clean))) {
			bad++;
			if (item)
				obs_data_release(item);
			continue;
		}

		obs_data_set_string(item, "name", clean);
		if (array_find_index(target, clean, &index))
			obs_data_array_erase(target, index);
		obs_data_array_push_back(target, item);
		obs_data_release(item);
		imported++;
	}

	obs_data_array_release(loaded);
	obs_data_release(root);

	if (replace) {
		if (imported > 0) {
			if (custom_array)
				obs_data_array_release(custom_array);
			custom_array = target;
			custom_loaded = true;
		} else {
			/* Never wipe the store because the file was empty or
			 * every entry was invalid. */
			obs_data_array_release(target);
		}
	}

	if (imported > 0 && !custom_write()) {
		/* The in-memory list no longer matches the file. */
		beauty_custom_presets_reload();
		if (skipped)
			*skipped = bad;
		if (write_failed)
			*write_failed = true;
		return 0;
	}

	if (skipped)
		*skipped = bad;

	return imported;
}

bool beauty_custom_presets_inspect(const char *path,
				   struct beauty_custom_preset_import_summary *out)
{
	obs_data_t *root;
	obs_data_array_t *loaded;
	size_t count;

	if (!out)
		return false;

	memset(out, 0, sizeof(*out));
	if (!path || !*path)
		return false;

	root = obs_data_create_from_json_file_safe(path, "bak");
	if (!root) {
		blog(LOG_WARNING, "[obs-beauty-filter] Could not inspect presets from '%s'", path);
		return false;
	}

	out->file_read = true;

	loaded = obs_data_get_array(root, "presets");
	if (!loaded) {
		obs_data_release(root);
		return true;
	}

	count = obs_data_array_count(loaded);
	out->total = count;
	if (count > BEAUTY_CUSTOM_PRESET_IMPORT_MAX) {
		out->invalid = count - BEAUTY_CUSTOM_PRESET_IMPORT_MAX;
		count = BEAUTY_CUSTOM_PRESET_IMPORT_MAX;
	}

	for (size_t i = 0; i < count; i++) {
		obs_data_t *item = obs_data_array_item(loaded, i);
		const char *name = item ? obs_data_get_string(item, "name") : NULL;
		char clean[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];

		if (!item || !beauty_custom_preset_name_normalise(name, clean, sizeof(clean))) {
			out->invalid++;
		} else {
			out->valid++;
			if (array_find_index(custom_array_get(), clean, NULL))
				out->conflicts++;
		}

		if (item)
			obs_data_release(item);
	}

	obs_data_array_release(loaded);
	obs_data_release(root);
	return true;
}
