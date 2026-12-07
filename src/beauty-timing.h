#pragma once

/*
 * OBS Beauty Filter - deferred GPU timing for the diagnostics page
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <graphics/graphics.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* One measurement every two seconds at 60 fps.  The read happens one second
 * later, so the query has long finished and the render thread never waits for
 * the frame it just submitted.  Both numbers count rendered frames, not wall
 * clock time, so a paused or hidden source simply stops measuring. */
#define BEAUTY_GPU_TIMING_INTERVAL 60u
#define BEAUTY_GPU_TIMING_DELAY 30u
#define BEAUTY_GPU_TIMING_HISTORY 30u

struct beauty_gpu_timing {
	gs_timer_t *timer;
	gs_timer_range_t *range;

	/* Ring of completed samples in milliseconds. */
	float history[BEAUTY_GPU_TIMING_HISTORY];
	size_t history_count;
	size_t history_next;

	uint32_t frame;
	uint32_t age;
	bool pending;
	bool was_enabled;
	/* A backend that cannot create a timer is not retried every frame. */
	bool unavailable;
};

/* Creates the timer on first use.  Must run inside the graphics context.
 * The timer range is optional: OpenGL only exposes single timers, so the
 * frequency falls back to nanoseconds there. */
bool beauty_gpu_timing_create(struct beauty_gpu_timing *timing);

/* Destroys the timer.  Must run inside the graphics context. */
void beauty_gpu_timing_destroy(struct beauty_gpu_timing *timing);

/* Call once per rendered frame, after the source capture and before the
 * filter passes.  Returns true when a new measurement was started; pass that
 * value to beauty_gpu_timing_end(). */
bool beauty_gpu_timing_begin(struct beauty_gpu_timing *timing, bool enabled);

/* Closes the measurement started by beauty_gpu_timing_begin(). */
void beauty_gpu_timing_end(struct beauty_gpu_timing *timing, bool started);

/* Call once per rendered frame, at the very end of the filter render.  Ages
 * the pending query and reads it only after BEAUTY_GPU_TIMING_DELAY frames.
 * This still runs while the control is off so a pending query is retired. */
void beauty_gpu_timing_tick(struct beauty_gpu_timing *timing);

bool beauty_gpu_timing_valid(const struct beauty_gpu_timing *timing);
size_t beauty_gpu_timing_samples(const struct beauty_gpu_timing *timing);
float beauty_gpu_timing_last(const struct beauty_gpu_timing *timing);
float beauty_gpu_timing_average(const struct beauty_gpu_timing *timing);

#ifdef __cplusplus
}
#endif
