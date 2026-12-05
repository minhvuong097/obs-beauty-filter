/*
 * OBS Beauty Filter - optional offline face detection
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Normalised coordinates use the video convention: (0,0) is the top-left
 * corner, x grows right and y grows down.  The detector output is mapped into
 * the same space as the heuristic face box, so the shader does not need to
 * know which detector produced it. */
struct beauty_face_landmarks {
	bool valid;
	float score; /* libfacedetection confidence, 0..100 */

	float center_x;
	float center_y;
	float half_w;
	float half_h;

	/* Subject's right eye (appears on the left side of the image). */
	float eye_right_x;
	float eye_right_y;
	/* Subject's left eye (appears on the right side of the image). */
	float eye_left_x;
	float eye_left_y;

	float mouth_x;
	float mouth_y;
	float mouth_half_w;
};

struct beauty_face_detector;

/* False when the plugin was built with a SIMD kernel this CPU cannot run.
 * The caller keeps the heuristic path in that case. */
bool beauty_face_detector_supported(void);

/* Starts the worker thread.  Returns NULL when unsupported or out of memory;
 * detection then stays disabled and the heuristic keeps working. */
struct beauty_face_detector *beauty_face_detector_create(void);
void beauty_face_detector_destroy(struct beauty_face_detector *detector);

/* Copies one RGBA8 frame into the detector queue and converts it to BGR while
 * copying.  Returns false when the previous frame has not been picked up yet;
 * the caller simply drops this frame.  The call never blocks on inference. */
bool beauty_face_detector_submit(struct beauty_face_detector *detector, const uint8_t *rgba,
				 uint32_t width, uint32_t height, uint32_t linesize);

/* Copies the latest result and clears the "new" flag.  A result with
 * valid == false means the detector ran and found no face above the score
 * threshold.  Returns false when there is no new result. */
bool beauty_face_detector_poll(struct beauty_face_detector *detector,
			       struct beauty_face_landmarks *out);

#ifdef __cplusplus
}
#endif
