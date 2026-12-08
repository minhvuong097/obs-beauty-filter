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

/* One measurement every BEAUTY_GPU_TIMING_INTERVAL rendered frames (one second
 * at 60 fps, two at 30 fps).  The read happens BEAUTY_GPU_TIMING_DELAY frames
 * later (half a second at 60 fps), so the query has long finished and the
 * render thread never waits for the frame it just submitted.  Both numbers
 * count rendered frames, not wall clock time, so a paused or hidden source
 * simply stops measuring. */
#define BEAUTY_GPU_TIMING_INTERVAL 60u
#define BEAUTY_GPU_TIMING_DELAY 30u
#define BEAUTY_GPU_TIMING_HISTORY 30u

/* TOTAL is the sum of the phase samples measured on the same frame.  The
 * phase timers run one after another because OpenGL does not allow two
 * GL_TIME_ELAPSED queries to be active at once; the sum still tells the user
 * what the beauty passes cost and shows which one dominates at 1440p/4K. */
enum beauty_gpu_phase {
	BEAUTY_GPU_PHASE_TOTAL = 0,
	BEAUTY_GPU_PHASE_MASK,
	BEAUTY_GPU_PHASE_BASE,
	BEAUTY_GPU_PHASE_FINAL,
	BEAUTY_GPU_PHASE_COUNT
};

struct beauty_gpu_timing {
	/* TOTAL has no timer; it is computed from the three phase timers. */
	gs_timer_t *timers[BEAUTY_GPU_PHASE_COUNT];
	gs_timer_range_t *range;

	/* Ring of completed samples in milliseconds, one ring per phase. */
	float history[BEAUTY_GPU_PHASE_COUNT][BEAUTY_GPU_TIMING_HISTORY];
	size_t history_count[BEAUTY_GPU_PHASE_COUNT];
	size_t history_next[BEAUTY_GPU_PHASE_COUNT];

	uint32_t frame;
	uint32_t age;
	bool pending;
	/* Set when the pending query describes a configuration that was just
	 * reset; its result is retired without being added to the history. */
	bool discard;
	/* True only on the frame that submitted the queries; phase_begin() uses
	 * it to start the nested timers exactly once per measurement. */
	bool sample_frame;
	bool phase_started[BEAUTY_GPU_PHASE_COUNT];
	bool was_enabled;
	/* A backend that cannot create a timer is not retried every frame. */
	bool unavailable;
};

/* Creates the timers on first use.  Must run inside the graphics context.
 * The timer range is optional: OpenGL only exposes single timers, so the
 * frequency falls back to nanoseconds there. */
bool beauty_gpu_timing_create(struct beauty_gpu_timing *timing);

/* Drops the history and discards a sample that is still in flight, so a
 * changed setting or render size never blends old readings into the average.
 * Must be called on the render thread. */
void beauty_gpu_timing_reset(struct beauty_gpu_timing *timing);

/* Destroys the timers.  Must run inside the graphics context. */
void beauty_gpu_timing_destroy(struct beauty_gpu_timing *timing);

/* Call once per rendered frame, after the source capture and before the
 * filter passes.  Returns true when a new measurement frame was started; pass
 * that value to beauty_gpu_timing_end(). */
bool beauty_gpu_timing_begin(struct beauty_gpu_timing *timing, bool enabled);

/* Starts one nested phase timer on the measurement frame.  Returns true when
 * the phase timer was started; pass that value to beauty_gpu_timing_phase_end(). */
bool beauty_gpu_timing_phase_begin(struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase);

/* Closes a nested phase timer. */
void beauty_gpu_timing_phase_end(struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase,
				 bool started);

/* Closes the measurement started by beauty_gpu_timing_begin(). */
void beauty_gpu_timing_end(struct beauty_gpu_timing *timing, bool started);

/* Call once per rendered frame, at the very end of the filter render.  Ages
 * the pending queries and reads them only after BEAUTY_GPU_TIMING_DELAY
 * frames.  This still runs while the control is off so a pending query is
 * retired. */
void beauty_gpu_timing_tick(struct beauty_gpu_timing *timing);

bool beauty_gpu_timing_valid(const struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase);
size_t beauty_gpu_timing_samples(const struct beauty_gpu_timing *timing,
				 enum beauty_gpu_phase phase);
float beauty_gpu_timing_last(const struct beauty_gpu_timing *timing, enum beauty_gpu_phase phase);
float beauty_gpu_timing_average(const struct beauty_gpu_timing *timing,
				enum beauty_gpu_phase phase);

#ifdef __cplusplus
}
#endif
