/*
 * OBS Beauty Filter - face-assist worker stress test
 *
 * Runs several detectors at once, each with its own worker thread, the way
 * several filter instances do in OBS.  It needs no libobs.  A plain run checks
 * that create/submit/poll/destroy work and that every detector delivers a
 * result; under ThreadSanitizer (tests/face-detect-tsan.sh) it also catches
 * data races between the workers, such as the unsynchronised first-use
 * initialisation inside libfacedetection.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "face-detect.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

#define DETECTORS 4
#define RESULTS_PER_DETECTOR 2

static const uint32_t FRAME_W = 160;
static const uint32_t FRAME_H = 120;

/* All workers must reach their first inference together; otherwise one of them
 * can finish the library's lazy initialisation before the next one starts and
 * the race would only show up now and then. */
static void run_detector(int id, std::atomic<int> *total, std::atomic<int> *ready)
{
	struct beauty_face_detector *detector = beauty_face_detector_create();
	std::vector<uint8_t> rgba((size_t)FRAME_W * FRAME_H * 4u);
	int received = 0;
	size_t i;

	/* Always release the barrier, even when create() fails: otherwise the
	 * other threads would spin forever and the test would hang instead of
	 * reporting the failure. */
	ready->fetch_add(1);
	if (!detector) {
		std::printf("detector %d: create failed\n", id);
		return;
	}

	/* Deterministic noise: no face, but the full network still runs. */
	for (i = 0; i < rgba.size(); ++i)
		rgba[i] = (uint8_t)((i * 7u + (size_t)id * 31u) & 0xffu);

	while (ready->load() < DETECTORS)
		std::this_thread::yield();

	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);

	while (received < RESULTS_PER_DETECTOR && std::chrono::steady_clock::now() < deadline) {
		struct beauty_face_landmarks landmarks;

		beauty_face_detector_submit(detector, rgba.data(), FRAME_W, FRAME_H, FRAME_W * 4u);
		if (beauty_face_detector_poll(detector, &landmarks))
			++received;
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	total->fetch_add(received);
	beauty_face_detector_destroy(detector);
}

int main()
{
	std::atomic<int> total(0);
	std::atomic<int> ready(0);
	std::vector<std::thread> threads;
	int i;

	if (!beauty_face_detector_supported()) {
		std::printf("skip: this CPU cannot run the face-assist kernel\n");
		return 0;
	}

	for (i = 0; i < DETECTORS; ++i)
		threads.emplace_back(run_detector, i, &total, &ready);
	for (auto &thread : threads)
		thread.join();

	std::printf("face-detect: %d of %d results received\n", total.load(),
		    DETECTORS * RESULTS_PER_DETECTOR);
	return total.load() == DETECTORS * RESULTS_PER_DETECTOR ? 0 : 1;
}
