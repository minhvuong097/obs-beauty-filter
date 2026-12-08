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

static bool beauty_gpu_phase_valid(enum beauty_gpu_phase phase)
{
	return phase >= BEAUTY_GPU_PHASE_TOTAL && phase < BEAUTY_GPU_PHASE_COUNT;
}

static void beauty_gpu_timing_clear_history(struct beauty_gpu_timing *timing)
{
	size_t phase;

	for (phase = 0; phase < BEAUTY_GPU_PHASE_COUNT; phase++) {
		timing->history_count[phase] = 0;
		timing->history_next[phase] = 0;
		memset(timing->history[phase], 0, sizeof(timing->history[phase]));
	}
}

void beauty_gpu_timing_reset(struct beauty_gpu_timing *timing)
{
	if (!timing)
		return;

	beauty_gpu_timing_clear_history(timing);
	if (timing->pending)
		timing->discard = true;
}

static void beauty_gpu_timing_push(struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase,
				   float milliseconds)
{
	size_t *next = &timing->history_next[phase];
	size_t *count = &timing->history_count[phase];

	timing->history[phase][*next] = milliseconds;
	*next = (*next + 1) % BEAUTY_GPU_TIMING_HISTORY;
	if (*count < BEAUTY_GPU_TIMING_HISTORY)
		(*count)++;
}

bool beauty_gpu_timing_create(struct beauty_gpu_timing *timing)
{
	size_t phase;

	if (!timing)
		return false;
	if (timing->timers[BEAUTY_GPU_PHASE_MASK])
		return true;
	if (timing->unavailable)
		return false;

	for (phase = BEAUTY_GPU_PHASE_MASK; phase < BEAUTY_GPU_PHASE_COUNT; phase++) {
		timing->timers[phase] = gs_timer_create();
		if (!timing->timers[phase]) {
			size_t created;

			for (created = BEAUTY_GPU_PHASE_MASK; created < phase; created++) {
				gs_timer_destroy(timing->timers[created]);
				timing->timers[created] = NULL;
			}
			timing->unavailable = true;
			return false;
		}
	}

	/* Optional on OpenGL; the single timers still work. */
	timing->range = gs_timer_range_create();
	return true;
}

void beauty_gpu_timing_destroy(struct beauty_gpu_timing *timing)
{
	size_t phase;

	if (!timing)
		return;

	for (phase = 0; phase < BEAUTY_GPU_PHASE_COUNT; phase++) {
		if (timing->timers[phase])
			gs_timer_destroy(timing->timers[phase]);
		timing->timers[phase] = NULL;
	}
	if (timing->range)
		gs_timer_range_destroy(timing->range);

	timing->range = NULL;
	timing->frame = 0;
	timing->age = 0;
	timing->pending = false;
	timing->discard = false;
	timing->sample_frame = false;
	memset(timing->phase_started, 0, sizeof(timing->phase_started));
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
	/* phase_started is deliberately not cleared here: it records which
	 * timers were submitted and is read back DELAY frames later, long after
	 * this frame.  It is reset when the next sample is submitted. */
	timing->sample_frame = false;

	if (!enabled || timing->pending || !timing->timers[BEAUTY_GPU_PHASE_MASK])
		return false;
	if ((timing->frame % BEAUTY_GPU_TIMING_INTERVAL) != 0)
		return false;

	memset(timing->phase_started, 0, sizeof(timing->phase_started));
	if (timing->range)
		gs_timer_range_begin(timing->range);
	timing->pending = true;
	timing->age = 0;
	timing->sample_frame = true;
	return true;
}

bool beauty_gpu_timing_phase_begin(struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase)
{
	if (!timing || !timing->sample_frame || !beauty_gpu_phase_valid(phase))
		return false;
	if (phase == BEAUTY_GPU_PHASE_TOTAL || !timing->timers[phase])
		return false;

	gs_timer_begin(timing->timers[phase]);
	timing->phase_started[phase] = true;
	return true;
}

void beauty_gpu_timing_phase_end(struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase,
				 bool started)
{
	if (!timing || !started || !beauty_gpu_phase_valid(phase) || !timing->timers[phase])
		return;

	gs_timer_end(timing->timers[phase]);
}

void beauty_gpu_timing_end(struct beauty_gpu_timing *timing, bool started)
{
	if (!timing || !started)
		return;

	if (timing->range)
		gs_timer_range_end(timing->range);
}

void beauty_gpu_timing_tick(struct beauty_gpu_timing *timing)
{
	uint64_t frequency = BEAUTY_GPU_TIMING_DEFAULT_FREQUENCY;
	double total_milliseconds = 0.0;
	bool have_sample = false;
	size_t phase;

	if (!timing || !timing->pending || !timing->timers[BEAUTY_GPU_PHASE_MASK])
		return;

	timing->age++;
	if (timing->age < BEAUTY_GPU_TIMING_DELAY)
		return;

	/* The queries are now at least DELAY rendered frames old.  Read them once
	 * and drop the sample when the backend reports a disjoint range or
	 * failure instead of blocking the render thread for another frame. */
	if (timing->discard) {
		timing->pending = false;
		timing->sample_frame = false;
		timing->discard = false;
		return;
	}

	timing->pending = false;
	timing->sample_frame = false;

	if (timing->range) {
		bool disjoint = false;

		if (!gs_timer_range_get_data(timing->range, &disjoint, &frequency))
			return;
		if (disjoint || frequency == 0)
			return;
	}

	for (phase = BEAUTY_GPU_PHASE_MASK; phase < BEAUTY_GPU_PHASE_COUNT; phase++) {
		uint64_t ticks = 0;
		double milliseconds;

		if (!timing->phase_started[phase])
			continue;
		if (!gs_timer_get_data(timing->timers[phase], &ticks))
			continue;

		milliseconds = (double)ticks * 1000.0 / (double)frequency;
		if (milliseconds < 0.0 || milliseconds > 1000.0)
			continue;

		beauty_gpu_timing_push(timing, (enum beauty_gpu_phase)phase, (float)milliseconds);
		total_milliseconds += milliseconds;
		have_sample = true;
	}

	if (have_sample)
		beauty_gpu_timing_push(timing, BEAUTY_GPU_PHASE_TOTAL, (float)total_milliseconds);
}

bool beauty_gpu_timing_valid(const struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase)
{
	return timing && beauty_gpu_phase_valid(phase) && timing->history_count[phase] > 0;
}

size_t beauty_gpu_timing_samples(const struct beauty_gpu_timing *timing,
				 enum beauty_gpu_phase phase)
{
	if (!timing || !beauty_gpu_phase_valid(phase))
		return 0;
	return timing->history_count[phase];
}

float beauty_gpu_timing_last(const struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase)
{
	size_t index;

	if (!beauty_gpu_timing_valid(timing, phase))
		return 0.0f;

	index = (timing->history_next[phase] + BEAUTY_GPU_TIMING_HISTORY - 1) %
		BEAUTY_GPU_TIMING_HISTORY;
	return timing->history[phase][index];
}

float beauty_gpu_timing_average(const struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase)
{
	double sum = 0.0;
	size_t i;

	if (!beauty_gpu_timing_valid(timing, phase))
		return 0.0f;

	for (i = 0; i < timing->history_count[phase]; i++)
		sum += timing->history[phase][i];

	return (float)(sum / (double)timing->history_count[phase]);
}
