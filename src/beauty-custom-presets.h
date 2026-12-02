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
 * preset, so hand-edited or older JSON files stay usable. */
bool beauty_custom_preset_apply(obs_data_t *settings, const char *name);

bool beauty_custom_preset_delete(const char *name);

/* Returns the index of name in the custom preset list.  The comparison is
 * case-insensitive and trims surrounding whitespace, matching save/delete. */
bool beauty_custom_preset_index_of(const char *name, size_t *index);

/* Writes every custom preset to path as a standalone JSON document that can be
 * copied to another machine.  Returns false if the file cannot be written. */
bool beauty_custom_presets_export(const char *path);

/* Merges the presets in path into the local store, replacing entries with the
 * same case-insensitive name.  Invalid names and entries beyond
 * BEAUTY_CUSTOM_PRESET_IMPORT_MAX are skipped and counted in *skipped (which
 * may be NULL).  Returns the number imported, or 0 when nothing was read.
 * *write_failed (which may be NULL) is set when entries were read but the
 * store could not be written. */
size_t beauty_custom_presets_import(const char *path, size_t *skipped, bool *write_failed);

/* Drops the in-memory cache.  The next call reloads from disk.  Useful for
 * tests and for picking up external edits. */
void beauty_custom_presets_reload(void);

#ifdef __cplusplus
}
#endif
