/*
 * OBS Beauty Filter - offline diagnostics for bug reports
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-diagnostics.h"
#include "beauty-presets.h"
#include "beauty-settings.h"

#include <graphics/graphics.h>
#include <util/bmem.h>
#include <util/platform.h>

#include <stdio.h>
#include <string.h>

#ifndef BEAUTY_VERSION
#define BEAUTY_VERSION "dev"
#endif

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static void copy_field(char *dst, size_t capacity, const char *value)
{
	if (!dst || capacity == 0)
		return;

	if (!value || !*value) {
		(void)snprintf(dst, capacity, "unknown");
		return;
	}

	(void)snprintf(dst, capacity, "%s", value);
}

static const char *platform_name(void)
{
#if defined(_WIN32)
	return "Windows";
#elif defined(__APPLE__)
	return "macOS";
#elif defined(__linux__)
	return "Linux";
#else
	return "Unknown OS";
#endif
}

static const char *architecture_name(void)
{
#if defined(_M_ARM64) || defined(__aarch64__)
	return "arm64";
#elif defined(_M_X64) || defined(__x86_64__)
	return "x86_64";
#elif defined(_M_IX86) || defined(__i386__)
	return "x86";
#else
	return "unknown";
#endif
}

static const char *graphics_name(const char *module)
{
	if (!module || !*module)
		return NULL;

	if (strstr(module, "d3d11"))
		return "Direct3D 11";
	if (strstr(module, "opengl"))
		return "OpenGL";
	if (strstr(module, "vulkan"))
		return "Vulkan";

	return module;
}

void beauty_diagnostics_collect(struct beauty_diagnostics *d, obs_source_t *context)
{
	struct obs_video_info ovi;
	char platform[64];
	char *log_dir;

	if (!d)
		return;

	memset(d, 0, sizeof(*d));

	(void)snprintf(platform, sizeof(platform), "%s %s", platform_name(), architecture_name());
	copy_field(d->plugin_version, sizeof(d->plugin_version), BEAUTY_VERSION);
	copy_field(d->obs_version, sizeof(d->obs_version), obs_get_version_string());
	copy_field(d->platform, sizeof(d->platform), platform);

	/* The GPU name is only valid while the graphics context is entered.
	 * obs_enter_graphics() is a no-op when OBS has no video yet, and
	 * gs_get_device_name() then returns NULL. */
	obs_enter_graphics();
	copy_field(d->gpu, sizeof(d->gpu), gs_get_device_name());
	obs_leave_graphics();

	if (obs_get_video_info(&ovi) && ovi.output_width > 0 && ovi.output_height > 0) {
		char video[96];
		char color[64];

		if (ovi.fps_den > 1)
			(void)snprintf(video, sizeof(video), "%ux%u @ %u/%u fps", ovi.output_width,
				       ovi.output_height, ovi.fps_num, ovi.fps_den);
		else
			(void)snprintf(video, sizeof(video), "%ux%u @ %u fps", ovi.output_width,
				       ovi.output_height, ovi.fps_num);

		(void)snprintf(color, sizeof(color), "%s, %s range",
			       get_video_colorspace_name(ovi.colorspace),
			       get_video_range_name(ovi.output_format, ovi.range));

		copy_field(d->video, sizeof(d->video), video);
		copy_field(d->color, sizeof(d->color), color);
		copy_field(d->graphics, sizeof(d->graphics), graphics_name(ovi.graphics_module));
	}

	copy_field(d->preset, sizeof(d->preset), "custom");
	copy_field(d->quality, sizeof(d->quality), "balanced");

	if (context) {
		obs_data_t *settings = obs_source_get_settings(context);

		if (settings) {
			const char *id = obs_data_get_string(settings, S_PRESET);
			const char *quality = obs_data_get_string(settings, S_QUALITY);
			char preset[96];

			if (beauty_preset_is_custom_id(id))
				(void)snprintf(preset, sizeof(preset), "%s", id);
			else if (id && *id && strcmp(id, "custom") != 0)
				(void)snprintf(preset, sizeof(preset), "%s (built-in)", id);
			else
				(void)snprintf(preset, sizeof(preset), "custom");

			copy_field(d->preset, sizeof(d->preset), preset);
			if (quality && *quality)
				copy_field(d->quality, sizeof(d->quality), quality);

			obs_data_release(settings);
		}
	}

	log_dir = os_get_config_path_ptr("obs-studio/logs");
	copy_field(d->log_dir, sizeof(d->log_dir), log_dir);
	bfree(log_dir);
}

void beauty_diagnostics_set_gpu_timing(struct beauty_diagnostics *d, bool enabled, bool valid,
				       double milliseconds, unsigned samples)
{
	if (!d)
		return;

	if (!enabled) {
		d->gpu_timing[0] = '\0';
		return;
	}

	if (valid)
		(void)snprintf(d->gpu_timing, sizeof(d->gpu_timing), "%.2f ms (average of %u)",
			       milliseconds, samples);
	else
		(void)snprintf(d->gpu_timing, sizeof(d->gpu_timing), "%s", "measuring");
}

size_t beauty_diagnostics_format(char *dst, size_t capacity, const struct beauty_diagnostics *d)
{
	int written;

	if (!dst || capacity == 0 || !d)
		return 0;

	written = snprintf(dst, capacity,
			   "obs-beauty-filter diagnostics\n"
			   "plugin:     %.*s\n"
			   "obs:        %.*s\n"
			   "platform:   %.*s\n"
			   "gpu:        %.*s\n"
			   "graphics:   %.*s\n"
			   "video:      %.*s\n"
			   "color:      %.*s\n"
			   "preset:     %.*s\n"
			   "quality:    %.*s\n"
			   "log folder: %.*s\n",
			   (int)sizeof(d->plugin_version) - 1,
			   d->plugin_version[0] ? d->plugin_version : "unknown",
			   (int)sizeof(d->obs_version) - 1,
			   d->obs_version[0] ? d->obs_version : "unknown",
			   (int)sizeof(d->platform) - 1, d->platform[0] ? d->platform : "unknown",
			   (int)sizeof(d->gpu) - 1, d->gpu[0] ? d->gpu : "unknown",
			   (int)sizeof(d->graphics) - 1, d->graphics[0] ? d->graphics : "unknown",
			   (int)sizeof(d->video) - 1, d->video[0] ? d->video : "unknown",
			   (int)sizeof(d->color) - 1, d->color[0] ? d->color : "unknown",
			   (int)sizeof(d->preset) - 1, d->preset[0] ? d->preset : "unknown",
			   (int)sizeof(d->quality) - 1, d->quality[0] ? d->quality : "unknown",
			   (int)sizeof(d->log_dir) - 1, d->log_dir[0] ? d->log_dir : "unknown");

	if (written < 0 || (size_t)written >= capacity)
		return 0;

	if (d->gpu_timing[0]) {
		int extra =
			snprintf(dst + written, capacity - (size_t)written, "gpu timing: %.*s\n",
				 (int)sizeof(d->gpu_timing) - 1, d->gpu_timing);

		if (extra < 0 || (size_t)extra >= capacity - (size_t)written)
			return 0;
		written += extra;
	}

	return (size_t)written;
}

size_t beauty_diagnostics_build(char *dst, size_t capacity, obs_source_t *context)
{
	struct beauty_diagnostics d;

	beauty_diagnostics_collect(&d, context);
	return beauty_diagnostics_format(dst, capacity, &d);
}

#if defined(_WIN32)
bool beauty_diagnostics_copy(const char *text)
{
	int length;
	HGLOBAL memory;
	WCHAR *buffer;
	bool copied = false;

	if (!text || !*text)
		return false;

	length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
	if (length <= 0)
		return false;

	memory = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)length * sizeof(WCHAR));
	if (!memory)
		return false;

	buffer = (WCHAR *)GlobalLock(memory);
	if (!buffer) {
		GlobalFree(memory);
		return false;
	}

	if (MultiByteToWideChar(CP_UTF8, 0, text, -1, buffer, length) == length) {
		GlobalUnlock(memory);
		if (OpenClipboard(NULL)) {
			if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory))
				copied = true;
			CloseClipboard();
		}
		if (!copied)
			GlobalFree(memory);
	} else {
		GlobalUnlock(memory);
		GlobalFree(memory);
	}

	return copied;
}
#else
bool beauty_diagnostics_copy(const char *text)
{
	UNUSED_PARAMETER(text);
	return false;
}
#endif

bool beauty_diagnostics_save(const char *text, char *path_out, size_t path_capacity)
{
	char *config_dir;
	FILE *file;
	size_t length;
	int written;
	bool saved;

	if (!text || !path_out || path_capacity == 0)
		return false;

	path_out[0] = '\0';

	config_dir = os_get_config_path_ptr("obs-studio");
	if (!config_dir)
		return false;

	written = snprintf(path_out, path_capacity, "%s/obs-beauty-filter-diagnostics.txt",
			   config_dir);
	bfree(config_dir);

	if (written < 0 || (size_t)written >= path_capacity) {
		path_out[0] = '\0';
		return false;
	}

	length = strlen(text);
	file = fopen(path_out, "wb");
	if (!file) {
		path_out[0] = '\0';
		return false;
	}

	saved = fwrite(text, 1, length, file) == length;
	if (fclose(file) != 0)
		saved = false;

	if (!saved)
		path_out[0] = '\0';

	return saved;
}
