#pragma once

/*
 * OBS Beauty Filter - offline diagnostics for bug reports
 *
 * The report is built locally from OBS' public API.  Nothing is sent over
 * the network: the caller either copies it to the clipboard or writes it to
 * a text file next to the OBS configuration.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <obs.h>

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BEAUTY_DIAGNOSTICS_MAX 2048
#define BEAUTY_DIAGNOSTICS_PATH_MAX 640

struct beauty_diagnostics {
	char plugin_version[32];
	char obs_version[64];
	char platform[64];
	char gpu[160];
	char graphics[64];
	char video[96];
	char color[64];
	char preset[96];
	char quality[32];
	char gpu_timing[64];
	char log_dir[BEAUTY_DIAGNOSTICS_PATH_MAX];
};

/* Fills d from the running OBS instance.  context may be NULL, but OBS must
 * already be started (the properties page always is). */
void beauty_diagnostics_collect(struct beauty_diagnostics *d, obs_source_t *context);

/* Adds the optional GPU timing result to the report.  A disabled control
 * leaves the line out entirely, so reports stay unchanged for users who do
 * not opt in. */
void beauty_diagnostics_set_gpu_timing(struct beauty_diagnostics *d, bool enabled, bool valid,
				       double milliseconds, unsigned samples);

/* Renders d as a copy-paste report.  Empty fields become "unknown".  Returns
 * the number of bytes written, or 0 when the report does not fit. */
size_t beauty_diagnostics_format(char *dst, size_t capacity, const struct beauty_diagnostics *d);

/* Convenience wrapper: collect + format. */
size_t beauty_diagnostics_build(char *dst, size_t capacity, obs_source_t *context);

/* Copies text to the system clipboard when the platform provides one.
 * Returns false elsewhere, so the caller can save a file instead. */
bool beauty_diagnostics_copy(const char *text);

/* Writes text to <OBS config>/obs-beauty-filter-diagnostics.txt and stores
 * the file path in path_out for the status message.  Returns false on any
 * I/O error, and never leaves a partial match in path_out. */
bool beauty_diagnostics_save(const char *text, char *path_out, size_t path_capacity);

#ifdef __cplusplus
}
#endif
