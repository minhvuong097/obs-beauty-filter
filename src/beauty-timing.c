/*
 * OBS Beauty Filter - deferred GPU timing for the diagnostics page
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-timing.h"

#include <string.h>

/* OpenGL timers report nanoseconds and gs_timer_range_create() returns NULL
 * there.  D3D11 supplies the real timestamp frequency through the range. */
#define BEAUTY_GPU_TIMING_DEFAULT_FREQUENCY 1000000000ull

static void beauty_gpu_timing_clear_history(struct beauty_gpu_timing *timing)
{
	timing->history_count = 0;
	timing->history_next = 0;
	memset(timing->history, 0, sizeof(timing->history));
}

static void beauty_gpu_timing_push(struct beauty_gpu_timing *timing, float milliseconds)
{
	timing->history[timing->history_next] = milliseconds;
	timing->history_next = (timing->history_next + 1) % BEAUTY_GPU_TIMING_HISTORY;
	if (timing->history_count < BEAUTY_GPU_TIMING_HISTORY)
		timing->history_count++;
}

bool beauty_gpu_timing_create(struct beauty_gpu_timing *timing)
{
	if (!timing)
		return false;
	if (timing->timer)
		return true;
	if (timing->unavailable)
		return false;

	timing->timer = gs_timer_create();
	if (!timing->timer) {
		timing->unavailable = true;
		return false;
	}

	/* Optional on OpenGL; the single timer still works. */
	timing->range = gs_timer_range_create();
	return true;
}

void beauty_gpu_timing_destroy(struct beauty_gpu_timing *timing)
{
	if (!timing)
		return;

	if (timing->range)
		gs_timer_range_destroy(timing->range);
	if (timing->timer)
		gs_timer_destroy(timing->timer);

	timing->range = NULL;
	timing->timer = NULL;
	timing->frame = 0;
	timing->age = 0;
	timing->pending = false;
	timing->was_enabled = false;
	timing->unavailable = false;
	beauty_gpu_timing_clear_history(timing);
}

bool beauty_gpu_timing_begin(struct beauty_gpu_timing *timing, bool enabled)
{
	if (!timing)
		return false;

	timing->frame++;

	/* A fresh enable must not blend in readings from the last session. */
	if (enabled && !timing->was_enabled)
		beauty_gpu_timing_clear_history(timing);
	timing->was_enabled = enabled;

	if (!enabled || timing->pending || !timing->timer)
		return false;
	if ((timing->frame % BEAUTY_GPU_TIMING_INTERVAL) != 0)
		return false;

	if (timing->range)
		gs_timer_range_begin(timing->range);
	gs_timer_begin(timing->timer);
	timing->pending = true;
	timing->age = 0;
	return true;
}

void beauty_gpu_timing_end(struct beauty_gpu_timing *timing, bool started)
{
	if (!timing || !started || !timing->timer)
		return;

	gs_timer_end(timing->timer);
	if (timing->range)
		gs_timer_range_end(timing->range);
}

void beauty_gpu_timing_tick(struct beauty_gpu_timing *timing)
{
	uint64_t frequency = BEAUTY_GPU_TIMING_DEFAULT_FREQUENCY;
	uint64_t ticks = 0;
	double milliseconds;

	if (!timing || !timing->pending || !timing->timer)
		return;

	timing->age++;
	if (timing->age < BEAUTY_GPU_TIMING_DELAY)
		return;

	/* The query is now at least DELAY rendered frames old.  Read it once and
	 * drop the sample when the backend reports a disjoint range or failure
	 * instead of blocking the render thread for another frame. */
	timing->pending = false;

	if (timing->range) {
		bool disjoint = false;

		if (!gs_timer_range_get_data(timing->range, &disjoint, &frequency))
			return;
		if (disjoint || frequency == 0)
			return;
	}

	if (!gs_timer_get_data(timing->timer, &ticks))
		return;

	milliseconds = (double)ticks * 1000.0 / (double)frequency;
	if (milliseconds < 0.0 || milliseconds > 1000.0)
		return;

	beauty_gpu_timing_push(timing, (float)milliseconds);
}

bool beauty_gpu_timing_valid(const struct beauty_gpu_timing *timing)
{
	return timing && timing->history_count > 0;
}

size_t beauty_gpu_timing_samples(const struct beauty_gpu_timing *timing)
{
	return timing ? timing->history_count : 0;
}

float beauty_gpu_timing_last(const struct beauty_gpu_timing *timing)
{
	size_t index;

	if (!timing || timing->history_count == 0)
		return 0.0f;

	index = (timing->history_next + BEAUTY_GPU_TIMING_HISTORY - 1) % BEAUTY_GPU_TIMING_HISTORY;
	return timing->history[index];
}

float beauty_gpu_timing_average(const struct beauty_gpu_timing *timing)
{
	double sum = 0.0;
	size_t i;

	if (!timing || timing->history_count == 0)
		return 0.0f;

	for (i = 0; i < timing->history_count; i++)
		sum += timing->history[i];

	return (float)(sum / (double)timing->history_count);
}
