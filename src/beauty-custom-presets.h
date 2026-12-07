#pragma once

/*
 * OBS Beauty Filter - user-defined preset persistence
 *
 * Custom presets are stored as a small JSON array in the module config
 * directory, so they survive scene-collection changes and OBS restarts.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <obs.h>

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BEAUTY_CUSTOM_PRESET_MAX_NAME 64

/* Upper bound on presets accepted from one imported file.  Keeps a corrupt or
 * hostile file from filling the config directory or the preset menu. */
#define BEAUTY_CUSTOM_PRESET_IMPORT_MAX 256

/* Summary produced by beauty_custom_presets_inspect() without changing the
 * store.  invalid counts reserved/empty names and entries past the import
 * limit; conflicts counts valid names already present in the store. */
struct beauty_custom_preset_import_summary {
	size_t total;
	size_t valid;
	size_t invalid;
	size_t conflicts;
	bool file_read;
};

/* Trims surrounding whitespace, rejects empty/reserved/control-character
 * names and writes the cleaned name to out.  Returns false on error. */
bool beauty_custom_preset_name_normalise(const char *name, char *out, size_t out_size);

size_t beauty_custom_preset_count(void);
bool beauty_custom_preset_name_at(size_t index, char *out, size_t out_size);
bool beauty_custom_preset_exists(const char *name);

/* Saves the creative controls from settings under name.  Overwrites an
 * existing preset with the same name (case-insensitive). */
bool beauty_custom_preset_save(const char *name, obs_data_t *settings);

/* Applies a saved preset.  Missing keys fall back to the built-in Default
 * preset, except Vibrance, Tint and Contrast: presets saved before 1.15.0 do
 * not contain them and must keep their original neutral colour. */
bool beauty_custom_preset_apply(obs_data_t *settings, const char *name);

bool beauty_custom_preset_delete(const char *name);

/* Result of a preset rename/duplicate.  The UI maps each value to a status
 * message so a conflict is not reported as a write failure. */
enum beauty_custom_preset_result {
	BEAUTY_CUSTOM_PRESET_OK = 0,
	BEAUTY_CUSTOM_PRESET_INVALID_NAME,
	BEAUTY_CUSTOM_PRESET_NOT_FOUND,
	BEAUTY_CUSTOM_PRESET_NAME_EXISTS,
	BEAUTY_CUSTOM_PRESET_WRITE_FAILED,
};

/* Renames a saved preset, keeping its values.  A case-only change is allowed;
 * any other name that already exists is rejected. */
enum beauty_custom_preset_result beauty_custom_preset_rename(const char *old_name,
							     const char *new_name);

/* Copies a saved preset under a new name.  The source is left untouched. */
enum beauty_custom_preset_result beauty_custom_preset_duplicate(const char *source_name,
								const char *new_name);

/* Sorts custom presets by name (case-insensitive) and persists the order.
 * Returns false only when the store cannot be written. */
bool beauty_custom_presets_sort(void);

/* Returns the index of name in the custom preset list.  The comparison is
 * case-insensitive and trims surrounding whitespace, matching save/delete. */
bool beauty_custom_preset_index_of(const char *name, size_t *index);

/* Writes every custom preset to path as a standalone JSON document that can be
 * copied to another machine.  Returns false if the file cannot be written. */
bool beauty_custom_presets_export(const char *path);

/* Merges the presets in path into the local store, replacing entries with the
 * same case-insensitive name.  Invalid names and entries beyond
 * BEAUTY_CUSTOM_PRESET_IMPORT_MAX are skipped and counted in *skipped (which
 * may be NULL).  When replace is true the existing custom presets are dropped
 * first, but only if the file contains at least one valid entry.  Returns the
 * number imported, or 0 when nothing was read.  *write_failed (which may be
 * NULL) is set when entries were read but the store could not be written. */
size_t beauty_custom_presets_import(const char *path, size_t *skipped, bool *write_failed,
				    bool replace);

/* Reads path and reports what an import would do without writing anything.
 * Returns false only when the file cannot be read; out->file_read is then
 * false.  A readable file with no array yields total == 0. */
bool beauty_custom_presets_inspect(const char *path,
				   struct beauty_custom_preset_import_summary *out);

/* Drops the in-memory cache.  The next call reloads from disk.  Useful for
 * tests and for picking up external edits. */
void beauty_custom_presets_reload(void);

#ifdef __cplusplus
}
#endif
