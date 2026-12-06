/*
 * OBS Beauty Filter - optional offline face detection
 *
 * Runs the vendored libfacedetection CNN on a small BGR copy of the frame in a
 * worker thread.  Nothing here touches the network, the GPU or the OBS source
 * lock; the render thread only copies pixels and polls the latest result.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "face-detect.h"

#include "third_party/libfacedetection/facedetectcnn.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <new>
#include <thread>
#include <vector>

#if defined(_ENABLE_AVX2) && defined(_MSC_VER)
#include <intrin.h>
#endif

/* libfacedetection returns a confidence in 0..100.  The spike found false
 * positives at 22..40 and no real face below 60 on the demo set. */
#define BEAUTY_FACE_SCORE_THRESHOLD 60

/* One face record plus the leading count.  The stride is documented in
 * facedetectcnn.h and has been stable across the pinned commit. */
#define BEAUTY_FACE_RESULT_STRIDE FACEDETECTION_RESULT_STRIDE_SHORTS

struct beauty_face_detector {
	std::thread worker;
	std::mutex mutex;
	std::condition_variable wake;

	/* Filled by submit(), consumed by the worker.  ``work`` is swapped with
	 * ``input`` under the lock so submit() never waits for inference. */
	std::vector<uint8_t> input;
	std::vector<uint8_t> work;
	uint32_t input_width = 0;
	uint32_t input_height = 0;
	bool input_ready = false;
	bool stop = false;

	beauty_face_landmarks result;
	bool result_new = false;
};

static bool beauty_face_cpu_supports_avx2(void)
{
#if defined(_ENABLE_AVX2) && defined(_MSC_VER)
	int info[4];

	__cpuid(info, 0);
	if (info[0] < 7)
		return false;
	__cpuidex(info, 7, 0);
	return (info[1] & (1 << 5)) != 0;
#elif defined(_ENABLE_AVX2)
	return __builtin_cpu_supports("avx2");
#else
	return true;
#endif
}

bool beauty_face_detector_supported(void)
{
	return beauty_face_cpu_supports_avx2();
}

/* facedetect_cnn() fills process-wide filter tables on first use
 * (param_initialized / g_pFilters) without any locking.  Every detector owns
 * its own worker, so two filter instances could otherwise initialise those
 * tables at the same time.  All inference therefore goes through one mutex;
 * it is never held together with detector->mutex, so it cannot deadlock and
 * the render thread never waits on it. */
static std::mutex &beauty_face_inference_mutex(void)
{
	static std::mutex mutex;

	return mutex;
}

/* May throw (std::bad_alloc from the buffer or from inside the library);
 * beauty_face_run() is the only caller and catches everything. */
static void beauty_face_infer(struct beauty_face_detector *detector, uint32_t width,
			      uint32_t height, beauty_face_landmarks &best)
{
	static const int stride = BEAUTY_FACE_RESULT_STRIDE;
	std::vector<unsigned char> buffer(FACEDETECTION_RESULT_BUFFER_SIZE);
	int *result;

	{
		std::lock_guard<std::mutex> inference_lock(beauty_face_inference_mutex());

		result = facedetect_cnn(buffer.data(), detector->work.data(), (int)width,
					(int)height, (int)width * 3);
	}
	if (result && result[0] > 0) {
		const int count = result[0];
		const short *records = (const short *)(result + 1);
		int i;

		for (i = 0; i < count; ++i) {
			const short *p = records + static_cast<std::ptrdiff_t>(stride) * i;
			const float score = (float)p[0];
			float x;
			float y;
			float w;
			float h;

			if (score < (float)BEAUTY_FACE_SCORE_THRESHOLD)
				continue;

			x = (float)p[1] / (float)width;
			y = (float)p[2] / (float)height;
			w = (float)p[3] / (float)width;
			h = (float)p[4] / (float)height;

			/* libfacedetection landmarks: 0/1 eyes, 2 nose, 3/4 mouth
			 * corners.  Keep the order from the detector; the shader
			 * treats the two eyes symmetrically. */
			const float eye0_x = (float)p[5] / (float)width;
			const float eye0_y = (float)p[6] / (float)height;
			const float eye1_x = (float)p[7] / (float)width;
			const float eye1_y = (float)p[8] / (float)height;
			const float mouth0_x = (float)p[11] / (float)width;
			const float mouth0_y = (float)p[12] / (float)height;
			const float mouth1_x = (float)p[13] / (float)width;
			const float mouth1_y = (float)p[14] / (float)height;

			if (!best.valid || score > best.score) {
				std::memset(&best, 0, sizeof(best));
				best.valid = true;
				best.score = score;
				best.center_x = x + w * 0.5f;
				best.center_y = y + h * 0.5f;
				best.half_w = w * 0.5f;
				best.half_h = h * 0.5f;
				best.eye_right_x = eye0_x;
				best.eye_right_y = eye0_y;
				best.eye_left_x = eye1_x;
				best.eye_left_y = eye1_y;
				best.mouth_x = (mouth0_x + mouth1_x) * 0.5f;
				best.mouth_y = (mouth0_y + mouth1_y) * 0.5f;
				best.mouth_half_w = std::max(std::abs(mouth1_x - mouth0_x),
							     std::abs(mouth1_y - mouth0_y)) *
						    0.5f;
			}
		}
	}
}

static void beauty_face_run(struct beauty_face_detector *detector, uint32_t width, uint32_t height)
{
	beauty_face_landmarks best;

	std::memset(&best, 0, sizeof(best));

	/* An exception must never leave the worker: it would call
	 * std::terminate() and take OBS down with it.  A failed run is reported
	 * as "no face", which the render thread already handles. */
	try {
		beauty_face_infer(detector, width, height, best);
	} catch (...) {
		std::memset(&best, 0, sizeof(best));
	}

	std::lock_guard<std::mutex> lock(detector->mutex);
	detector->result = best;
	detector->result_new = true;
}

static void beauty_face_worker(struct beauty_face_detector *detector)
{
	for (;;) {
		std::unique_lock<std::mutex> lock(detector->mutex);
		uint32_t width;
		uint32_t height;

		detector->wake.wait(lock,
				    [detector] { return detector->stop || detector->input_ready; });
		if (detector->stop)
			return;

		detector->work.swap(detector->input);
		detector->input_ready = false;
		/* Copy the dimensions before unlocking: submit() reuses the input
		 * buffer and its size fields for the next frame. */
		width = detector->input_width;
		height = detector->input_height;
		lock.unlock();

		beauty_face_run(detector, width, height);
	}
}

struct beauty_face_detector *beauty_face_detector_create(void)
{
	struct beauty_face_detector *detector;

	if (!beauty_face_detector_supported())
		return NULL;

	detector = new (std::nothrow) beauty_face_detector();
	if (!detector)
		return NULL;

	try {
		detector->worker = std::thread(beauty_face_worker, detector);
	} catch (...) {
		delete detector;
		return NULL;
	}

	return detector;
}

void beauty_face_detector_destroy(struct beauty_face_detector *detector)
{
	if (!detector)
		return;

	{
		std::lock_guard<std::mutex> lock(detector->mutex);
		detector->stop = true;
	}
	detector->wake.notify_one();
	if (detector->worker.joinable())
		detector->worker.join();

	delete detector;
}

static bool beauty_face_submit_impl(struct beauty_face_detector *detector, const uint8_t *rgba,
				    uint32_t width, uint32_t height, uint32_t linesize)
{
	size_t row;
	size_t size;

	if (!detector || !rgba || width < 2 || height < 2)
		return false;

	std::lock_guard<std::mutex> lock(detector->mutex);
	if (detector->input_ready || detector->stop)
		return false;
	if (width > 4096 || height > 4096)
		return false;
	if (linesize < (size_t)width * 4u)
		return false;

	size = (size_t)width * (size_t)height * 3u;
	detector->input.resize(size);
	detector->input_width = width;
	detector->input_height = height;

	/* RGBA -> BGR.  The detector was trained on BGR images and ignores the
	 * alpha channel, so a plain channel shuffle is enough. */
	for (row = 0; row < height; ++row) {
		const uint8_t *src = rgba + row * linesize;
		uint8_t *dst = detector->input.data() + row * (size_t)width * 3u;
		uint32_t x;

		for (x = 0; x < width; ++x) {
			dst[x * 3u + 0u] = src[x * 4u + 2u];
			dst[x * 3u + 1u] = src[x * 4u + 1u];
			dst[x * 3u + 2u] = src[x * 4u + 0u];
		}
	}

	detector->input_ready = true;
	detector->wake.notify_one();
	return true;
}

/* Called from C (the render thread): a C++ exception must not cross this
 * boundary.  std::vector::resize() can throw std::bad_alloc, so a failure here
 * just drops the frame. */
bool beauty_face_detector_submit(struct beauty_face_detector *detector, const uint8_t *rgba,
				 uint32_t width, uint32_t height, uint32_t linesize)
{
	try {
		return beauty_face_submit_impl(detector, rgba, width, height, linesize);
	} catch (...) {
		return false;
	}
}

bool beauty_face_detector_poll(struct beauty_face_detector *detector,
			       struct beauty_face_landmarks *out)
{
	bool available;

	if (!detector || !out)
		return false;

	std::lock_guard<std::mutex> lock(detector->mutex);
	if (!detector->result_new)
		return false;

	*out = detector->result;
	detector->result_new = false;
	available = true;
	return available;
}
