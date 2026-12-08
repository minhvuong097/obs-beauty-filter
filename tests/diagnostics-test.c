/*
 * Unit test for the offline diagnostics report.
 *
 * The report layout is what users paste into a bug report, so the field
 * names, alignment and truncation behaviour are part of the contract.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-diagnostics.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void expect(bool condition, const char *message)
{
	if (!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		failures++;
	}
}

static void expect_contains(const char *report, const char *needle)
{
	if (!strstr(report, needle)) {
		fprintf(stderr, "FAIL: report is missing '%s'\n", needle);
		failures++;
	}
}

static void fill(struct beauty_diagnostics *d)
{
	memset(d, 0, sizeof(*d));

	(void)snprintf(d->plugin_version, sizeof(d->plugin_version), "%s", "1.11.0");
	(void)snprintf(d->obs_version, sizeof(d->obs_version), "%s", "33.0.3");
	(void)snprintf(d->platform, sizeof(d->platform), "%s", "Windows x86_64");
	(void)snprintf(d->gpu, sizeof(d->gpu), "%s", "NVIDIA GeForce RTX 4070");
	(void)snprintf(d->graphics, sizeof(d->graphics), "%s", "Direct3D 11");
	(void)snprintf(d->video, sizeof(d->video), "%s", "1920x1080 @ 60 fps");
	(void)snprintf(d->color, sizeof(d->color), "%s", "Rec. 709, Full range");
	(void)snprintf(d->preset, sizeof(d->preset), "%s", "cinema (built-in)");
	(void)snprintf(d->quality, sizeof(d->quality), "%s", "high");
	(void)snprintf(d->log_dir, sizeof(d->log_dir), "%s",
		       "C:/Users/test/AppData/Roaming/obs-studio/logs");
}

static void check_full_report(void)
{
	static const char *const expected[] = {
		"obs-beauty-filter diagnostics\n",
		"plugin:     1.11.0",
		"obs:        33.0.3",
		"platform:   Windows x86_64",
		"gpu:        NVIDIA GeForce RTX 4070",
		"graphics:   Direct3D 11",
		"video:      1920x1080 @ 60 fps",
		"color:      Rec. 709, Full range",
		"preset:     cinema (built-in)",
		"quality:    high",
		"log folder: C:/Users/test/AppData/Roaming/obs-studio/logs",
	};
	struct beauty_diagnostics d;
	char report[BEAUTY_DIAGNOSTICS_MAX];
	size_t length;

	fill(&d);
	length = beauty_diagnostics_format(report, sizeof(report), &d);

	expect(length > 0, "full report fits the buffer");
	expect(length == strlen(report), "reported length matches the string");
	expect(report[length - 1] == '\n', "report ends with a newline");

	for (size_t i = 0; i < OBS_COUNTOF(expected); i++)
		expect_contains(report, expected[i]);
}

static void check_unknown_fields(void)
{
	struct beauty_diagnostics d;
	char report[BEAUTY_DIAGNOSTICS_MAX];

	memset(&d, 0, sizeof(d));

	expect(beauty_diagnostics_format(report, sizeof(report), &d) > 0,
	       "an empty struct still renders a report");
	expect_contains(report, "gpu:        unknown");
	expect_contains(report, "video:      unknown");
	expect_contains(report, "preset:     unknown");
	expect_contains(report, "log folder: unknown");
}

static void check_gpu_timing(void)
{
	struct beauty_diagnostics d;
	char report[BEAUTY_DIAGNOSTICS_MAX];

	fill(&d);
	expect(beauty_diagnostics_format(report, sizeof(report), &d) > 0,
	       "report without GPU timing formats");
	expect(strstr(report, "gpu timing:") == NULL, "GPU timing is omitted when disabled");

	beauty_diagnostics_set_gpu_timing(&d, true, false, 0.0, 0);
	expect(beauty_diagnostics_format(report, sizeof(report), &d) > 0,
	       "measuring report formats");
	expect_contains(report, "gpu timing: measuring");

	beauty_diagnostics_set_gpu_timing(&d, true, true, 1.826, 12);
	expect(beauty_diagnostics_format(report, sizeof(report), &d) > 0,
	       "measured report formats");
	expect_contains(report, "gpu timing: 1.83 ms (average of 12)");
	expect(strstr(report, "log folder:") < strstr(report, "gpu timing:"),
	       "GPU timing follows the log folder");

	beauty_diagnostics_set_gpu_timing(&d, false, true, 1.826, 12);
	expect(beauty_diagnostics_format(report, sizeof(report), &d) > 0,
	       "disabled report formats");
	expect(strstr(report, "gpu timing:") == NULL, "disabling removes the line again");
}

static void check_truncation(void)
{
	struct beauty_diagnostics d;
	char report[32];

	fill(&d);
	memset(report, 'x', sizeof(report));

	expect(beauty_diagnostics_format(report, sizeof(report), &d) == 0,
	       "a short buffer is rejected instead of returning a partial report");
	expect(report[sizeof(report) - 1] == '\0', "the short buffer stays terminated");

	expect(beauty_diagnostics_format(report, 1, &d) == 0, "a one-byte buffer is rejected");
	expect(beauty_diagnostics_format(NULL, sizeof(report), &d) == 0,
	       "a NULL buffer is rejected");
	expect(beauty_diagnostics_format(report, sizeof(report), NULL) == 0,
	       "a NULL struct is rejected");
}

int main(void)
{
	check_full_report();
	check_unknown_fields();
	check_gpu_timing();
	check_truncation();

	if (failures) {
		fprintf(stderr, "%d diagnostics test failure(s)\n", failures);
		return 1;
	}

	printf("OK: diagnostics report layout, unknown fields and truncation verified\n");
	return 0;
}
