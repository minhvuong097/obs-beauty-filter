/*
 * Standalone load/render test for obs-beauty-filter.
 *
 * Usage:
 *   beauty-load-test <plugin-binary> <module-data-dir> [image-source-binary]
 * [image-source-data-dir]
 *
 * The optional image-source module is used to create sources so the filter
 * render path, mask output, face zones, teeth/eye enhancement, opacity
 * blending and HDR preservation can be checked.  Without it, the test only
 * verifies that the module loads, registers the filter and compiles the
 * effect.  Set OBS_BEAUTY_DATA_PATH to the OBS libobs data directory when
 * libobs cannot locate its own effect files (for example on Windows CI).
 * Use forward slashes: OBS locates #include files relative to the last '/'.
 */

#include "beauty-timing.h"

#include <obs.h>
#include <obs-module.h>
#include <graphics/graphics.h>
#include <graphics/vec4.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __linux__
#include "face-detect.h"

#include <dirent.h>
#include <time.h>

/* OBS defers obs_source_update() for video sources until the next video tick,
 * and this headless harness has no video thread.  libobs exports the internal
 * tick, so drive it here to apply a settings change before rendering. */
extern void obs_source_video_tick(obs_source_t *source, float seconds);
#endif

static int fail(const char *message)
{
	fprintf(stderr, "FAIL: %s\n", message);
	return 1;
}

static bool source_valid(obs_source_t *source)
{
	/* OBS keeps an invalid source object to avoid losing user settings. */
	return source && !obs_obj_invalid(source) && obs_obj_get_data(source);
}

static bool load_module(const char *binary, const char *data_path)
{
	obs_module_t *module = NULL;
	const int result = obs_open_module(&module, binary, data_path);

	if (result != MODULE_SUCCESS) {
		fprintf(stderr, "Cannot open module '%s' (error %d)\n", binary, result);
		return false;
	}
	if (!obs_init_module(module)) {
		fprintf(stderr, "Cannot initialize module '%s'\n", binary);
		return false;
	}
	return true;
}

static bool render_pixel(obs_source_t *source, uint32_t width, uint32_t height, uint32_t x,
			 uint32_t y, uint8_t out[4])
{
	bool ok = false;

	obs_enter_graphics();

	gs_texrender_t *render = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	gs_stagesurf_t *stage = NULL;

	if (render && gs_texrender_begin(render, width, height)) {
		gs_ortho(0.0f, (float)width, 0.0f, (float)height, -100.0f, 100.0f);

		struct vec4 clear_color;
		vec4_set(&clear_color, 0.0f, 0.0f, 1.0f, 1.0f);
		gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);

		obs_source_video_render(source);
		gs_texrender_end(render);

		gs_texture_t *texture = gs_texrender_get_texture(render);
		stage = gs_stagesurface_create(width, height, GS_RGBA);

		if (texture && stage) {
			uint8_t *pixels = NULL;
			uint32_t linesize = 0;

			gs_stage_texture(stage, texture);
			if (gs_stagesurface_map(stage, &pixels, &linesize)) {
				const uint32_t row = y;
				const uint8_t *px = pixels + row * linesize + x * 4;
				memcpy(out, px, 4);
				gs_stagesurface_unmap(stage);
				ok = true;
			}
		}
	}

	gs_stagesurface_destroy(stage);
	gs_texrender_destroy(render);
	obs_leave_graphics();

	return ok;
}

static bool render_center(obs_source_t *source, uint32_t width, uint32_t height, uint8_t out[4])
{
	return render_pixel(source, width, height, width / 2, height / 2, out);
}

/* Submit frames without staging a readback.  Used by the GPU timer, which
 * needs enough rendered frames to age its query but does not inspect pixels. */
static bool render_frames(obs_source_t *source, uint32_t width, uint32_t height, int frames)
{
	bool ok = false;

	obs_enter_graphics();

	gs_texrender_t *render = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	if (render && gs_texrender_begin(render, width, height)) {
		for (int i = 0; i < frames; i++) {
			struct vec4 clear_color;

			vec4_set(&clear_color, 0.0f, 0.0f, 1.0f, 1.0f);
			gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);
			gs_ortho(0.0f, (float)width, 0.0f, (float)height, -100.0f, 100.0f);
			obs_source_video_render(source);
		}
		gs_texrender_end(render);
		ok = true;
	}

	gs_texrender_destroy(render);
	obs_leave_graphics();
	return ok;
}

#ifdef __linux__
static int thread_count(void)
{
	DIR *dir = opendir("/proc/self/task");
	struct dirent *entry;
	int count = 0;

	if (!dir)
		return -1;

	while ((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] != '.')
			count++;
	}
	closedir(dir);
	return count;
}

static void sleep_ms(long milliseconds)
{
	struct timespec delay;

	delay.tv_sec = milliseconds / 1000;
	delay.tv_nsec = (milliseconds % 1000) * 1000000L;
	nanosleep(&delay, NULL);
}

/* Earlier tests release their filters asynchronously.  Wait until two samples
 * agree so their detector threads are not mistaken for the ones this test
 * creates. */
static int stable_thread_count(void)
{
	int previous = thread_count();
	int current;
	int attempt;

	for (attempt = 0; attempt < 50; attempt++) {
		sleep_ms(40);
		current = thread_count();
		if (current > 0 && current == previous)
			return current;
		previous = current;
	}
	return previous;
}
#endif

static float half_to_float(uint16_t h)
{
	const uint32_t sign = (uint32_t)(h & 0x8000u) << 16;
	const uint32_t exponent = (h >> 10) & 0x1fu;
	uint32_t mantissa = h & 0x3ffu;
	uint32_t bits;

	if (exponent == 0) {
		if (mantissa == 0) {
			bits = sign;
		} else {
			uint32_t e = 127 - 15 + 1;
			while (!(mantissa & 0x400u)) {
				mantissa <<= 1;
				--e;
			}
			mantissa &= 0x3ffu;
			bits = sign | (e << 23) | (mantissa << 13);
		}
	} else if (exponent == 31) {
		bits = sign | 0x7f800000u | (mantissa << 13);
	} else {
		bits = sign | ((exponent + 127 - 15) << 23) | (mantissa << 13);
	}

	float value;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

/*
 * Render a single pixel from an HDR target.  Used to prove that the filter
 * processes linear HDR data instead of bypassing the source, and that both
 * Rec.709 extended and scRGB (80-nit nominal) keep their scale.
 */
static bool render_pixel_hdr(obs_source_t *source, uint32_t width, uint32_t height, uint32_t x,
			     uint32_t y, enum gs_color_space space, float out[4])
{
	bool ok = false;

	obs_enter_graphics();

	gs_texrender_t *render = gs_texrender_create(GS_RGBA16F, GS_ZS_NONE);
	gs_stagesurf_t *stage = NULL;

	if (render && gs_texrender_begin_with_color_space(render, width, height, space)) {
		gs_ortho(0.0f, (float)width, 0.0f, (float)height, -100.0f, 100.0f);

		struct vec4 clear_color;
		vec4_set(&clear_color, 0.0f, 0.0f, 0.0f, 1.0f);
		gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);

		obs_source_video_render(source);
		gs_texrender_end(render);

		gs_texture_t *texture = gs_texrender_get_texture(render);
		stage = gs_stagesurface_create(width, height, GS_RGBA16F);

		if (texture && stage) {
			uint8_t *pixels = NULL;
			uint32_t linesize = 0;

			gs_stage_texture(stage, texture);
			if (gs_stagesurface_map(stage, &pixels, &linesize)) {
				const uint32_t row = y;
				const uint8_t *px = pixels + row * linesize + x * 8;
				const uint16_t *half = (const uint16_t *)px;
				for (int i = 0; i < 4; ++i)
					out[i] = half_to_float(half[i]);
				gs_stagesurface_unmap(stage);
				ok = true;
			}
		}
	}

	gs_stagesurface_destroy(stage);
	gs_texrender_destroy(render);
	obs_leave_graphics();

	return ok;
}

/* ------------------------------------------------------------------------- */
/* Synthetic test pattern source                                             */
/* ------------------------------------------------------------------------- */

#define PATTERN_WIDTH 1280
#define PATTERN_HEIGHT 720

struct pattern_data {
	enum gs_color_space space;
	bool textured;
	bool chroma;
};

static const char *pattern_get_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return "Beauty Test Pattern";
}

static void *pattern_create(obs_data_t *settings, obs_source_t *source)
{
	struct pattern_data *pattern = bzalloc(sizeof(*pattern));
	UNUSED_PARAMETER(source);
	pattern->space = (enum gs_color_space)obs_data_get_int(settings, "space");
	pattern->textured = obs_data_get_bool(settings, "textured");
	pattern->chroma = obs_data_get_bool(settings, "chroma");
	if (pattern->space == GS_CS_SRGB && obs_data_get_bool(settings, "hdr"))
		pattern->space = GS_CS_709_EXTENDED;
	return pattern;
}

static void pattern_destroy(void *data)
{
	bfree(data);
}

static uint32_t pattern_width(void *data)
{
	UNUSED_PARAMETER(data);
	return PATTERN_WIDTH;
}

static uint32_t pattern_height(void *data)
{
	UNUSED_PARAMETER(data);
	return PATTERN_HEIGHT;
}

static enum gs_color_space pattern_color_space(void *data, size_t count,
					       const enum gs_color_space *preferred_spaces)
{
	struct pattern_data *pattern = data;
	UNUSED_PARAMETER(count);
	UNUSED_PARAMETER(preferred_spaces);
	return pattern->space;
}

static void pattern_solid_rect(gs_eparam_t *color_param, float x, float y, float w, float h,
			       float r, float g, float b)
{
	struct vec4 color;
	vec4_set(&color, r, g, b, 1.0f);
	gs_effect_set_vec4(color_param, &color);

	gs_matrix_push();
	gs_matrix_translate3f(x, y, 0.0f);
	gs_draw_sprite(NULL, 0, (uint32_t)w, (uint32_t)h);
	gs_matrix_pop();
}

static void pattern_render(void *data, gs_effect_t *effect)
{
	struct pattern_data *pattern = data;
	int x;
	UNUSED_PARAMETER(effect);

	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	gs_eparam_t *color = gs_effect_get_param_by_name(solid, "color");
	gs_technique_t *tech = gs_effect_get_technique(solid, "Solid");
	const bool previous_srgb = gs_framebuffer_srgb_enabled();

	/* The SDR pattern supplies display-referred values; keep the write path
	 * raw so the filter sees exactly the colours described below. */
	if (pattern->space == GS_CS_SRGB)
		gs_enable_framebuffer_srgb(false);

	gs_technique_begin(tech);
	gs_technique_begin_pass(tech, 0);

	if (pattern->space != GS_CS_SRGB) {
		/* 4.0 is four times SDR white.  A filter that bypasses or
		 * clamps HDR cannot preserve it. */
		pattern_solid_rect(color, 0.0f, 0.0f, PATTERN_WIDTH, PATTERN_HEIGHT, 4.0f, 0.4f,
				   0.4f);
	} else {
		pattern_solid_rect(color, 0.0f, 0.0f, PATTERN_WIDTH, PATTERN_HEIGHT, 0.08f, 0.16f,
				   0.32f);
		pattern_solid_rect(color, 400.0f, 100.0f, 480.0f, 520.0f, 200.0f / 255.0f,
				   150.0f / 255.0f, 120.0f / 255.0f);
		if (pattern->textured) {
			/* 10 px alternation of two close skin tones, similar
			 * in scale to pores and fine lines at 720p.  A blur
			 * that ignores detail should flatten it to the mean. */
			for (x = 0; x < 48; ++x) {
				if (x & 1)
					pattern_solid_rect(color, 400.0f + (float)x * 10.0f, 100.0f,
							   10.0f, 520.0f, 188.0f / 255.0f,
							   140.0f / 255.0f, 112.0f / 255.0f);
				else
					pattern_solid_rect(color, 400.0f + (float)x * 10.0f, 100.0f,
							   10.0f, 520.0f, 200.0f / 255.0f,
							   150.0f / 255.0f, 120.0f / 255.0f);
			}
		}
		if (pattern->chroma) {
			/* Ten-pixel stripes with a strong red/green chroma
			 * difference and only a small luma step, so even-tone
			 * smoothing can be measured without mistaking it for
			 * ordinary luminance detail removal. */
			for (x = 0; x < 10; ++x) {
				if (x & 1)
					pattern_solid_rect(color, 400.0f + (float)x * 10.0f, 520.0f,
							   10.0f, 80.0f, 178.0f / 255.0f,
							   158.0f / 255.0f, 108.0f / 255.0f);
				else
					pattern_solid_rect(color, 400.0f + (float)x * 10.0f, 520.0f,
							   10.0f, 80.0f, 218.0f / 255.0f,
							   148.0f / 255.0f, 128.0f / 255.0f);
			}
		}
		pattern_solid_rect(color, 520.0f, 280.0f, 60.0f, 40.0f, 215.0f / 255.0f,
				   215.0f / 255.0f, 215.0f / 255.0f);
		pattern_solid_rect(color, 700.0f, 280.0f, 60.0f, 40.0f, 215.0f / 255.0f,
				   215.0f / 255.0f, 215.0f / 255.0f);
		pattern_solid_rect(color, 600.0f, 470.0f, 80.0f, 40.0f, 200.0f / 255.0f,
				   198.0f / 255.0f, 195.0f / 255.0f);
	}

	gs_technique_end_pass(tech);
	gs_technique_end(tech);

	gs_enable_framebuffer_srgb(previous_srgb);
}

static struct obs_source_info test_pattern_info = {
	.id = "beauty_test_pattern",
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_SRGB,
	.get_name = pattern_get_name,
	.create = pattern_create,
	.destroy = pattern_destroy,
	.get_width = pattern_width,
	.get_height = pattern_height,
	.video_render = pattern_render,
	.video_get_color_space = pattern_color_space,
};

/* ------------------------------------------------------------------------- */
/* Helpers                                                                   */
/* ------------------------------------------------------------------------- */

static int abs_int(int value)
{
	return value < 0 ? -value : value;
}

static int luma8(const uint8_t px[4])
{
	return (px[0] * 299 + px[1] * 587 + px[2] * 114) / 1000;
}

static int rg_chroma(const uint8_t px[4])
{
	return (int)px[0] - (int)px[1];
}

static bool color_near(const uint8_t px[4], int r, int g, int b, int tolerance)
{
	return px[3] >= 250 && abs_int((int)px[0] - r) <= tolerance &&
	       abs_int((int)px[1] - g) <= tolerance && abs_int((int)px[2] - b) <= tolerance;
}

/*
 * Exercise the deferred GPU timer without the filter.  The query must survive
 * enough submitted frames, then return a sane millisecond value without
 * blocking on a fresh submission.  A backend that cannot create a timer is
 * reported as a skip: the filter has to keep rendering there as well.
 */
static bool timing_frame(struct beauty_gpu_timing *timing)
{
	const bool started = beauty_gpu_timing_begin(timing, true);
	const bool phase_started = beauty_gpu_timing_phase_begin(timing, BEAUTY_GPU_PHASE_FINAL);
	struct vec4 clear_color;

	vec4_set(&clear_color, 0.1f, 0.2f, 0.3f, 1.0f);
	gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);
	beauty_gpu_timing_phase_end(timing, BEAUTY_GPU_PHASE_FINAL, phase_started);
	beauty_gpu_timing_end(timing, started);
	beauty_gpu_timing_tick(timing);
	return started;
}

static void timing_run_frames(struct beauty_gpu_timing *timing, uint32_t frames)
{
	for (uint32_t frame = 0; frame < frames; frame++)
		timing_frame(timing);
}

/* Runs until a measurement is submitted, which happens every INTERVAL
 * rendered frames.  The frame counter is not reset by beauty_gpu_timing_reset(),
 * so tests must not assume the next sample arrives after a fixed number of
 * frames. */
static bool timing_wait_for_submit(struct beauty_gpu_timing *timing)
{
	for (uint32_t frame = 0; frame < BEAUTY_GPU_TIMING_INTERVAL + 2; frame++) {
		if (timing_frame(timing))
			return true;
	}
	return false;
}

static int test_gpu_timing(void)
{
	struct beauty_gpu_timing timing = {0};
	gs_texrender_t *render = NULL;
	int result = 0;

	obs_enter_graphics();

	render = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	if (!render) {
		obs_leave_graphics();
		return fail("GPU timing render target");
	}

	if (!beauty_gpu_timing_create(&timing)) {
		printf("SKIP: GPU timing queries are unavailable on this backend\n");
		gs_texrender_destroy(render);
		obs_leave_graphics();
		return 0;
	}

	if (!gs_texrender_begin(render, 64, 64)) {
		beauty_gpu_timing_destroy(&timing);
		gs_texrender_destroy(render);
		obs_leave_graphics();
		return fail("GPU timing texrender");
	}
	timing_run_frames(&timing, BEAUTY_GPU_TIMING_INTERVAL + BEAUTY_GPU_TIMING_DELAY + 10);

	if (!beauty_gpu_timing_valid(&timing, BEAUTY_GPU_PHASE_TOTAL)) {
		result = fail("GPU timing produced no total sample");
	} else if (!beauty_gpu_timing_valid(&timing, BEAUTY_GPU_PHASE_FINAL)) {
		result = fail("GPU timing produced no phase sample");
	} else {
		const float total = beauty_gpu_timing_average(&timing, BEAUTY_GPU_PHASE_TOTAL);
		const float final = beauty_gpu_timing_average(&timing, BEAUTY_GPU_PHASE_FINAL);

		printf("GPU timing sample: total %.3f ms, final %.3f ms (%zu samples)\n",
		       (double)total, (double) final,
		       beauty_gpu_timing_samples(&timing, BEAUTY_GPU_PHASE_TOTAL));
		if (!(total >= 0.0f && total <= 1000.0f))
			result = fail("GPU total sample is out of range");
		if (!(final >= 0.0f && final <= 1000.0f))
			result = fail("GPU phase sample is out of range");
	}

	/* A reset must clear the history and the measurement must resume.  The
	 * test waits for the next submission instead of assuming a fixed frame
	 * offset because the frame counter deliberately survives a reset. */
	beauty_gpu_timing_reset(&timing);
	if (beauty_gpu_timing_samples(&timing, BEAUTY_GPU_PHASE_TOTAL) != 0 ||
	    beauty_gpu_timing_valid(&timing, BEAUTY_GPU_PHASE_TOTAL) ||
	    beauty_gpu_timing_valid(&timing, BEAUTY_GPU_PHASE_FINAL))
		result = fail("GPU timing reset did not clear the history");

	if (!result && !timing_wait_for_submit(&timing))
		result = fail("GPU timing did not submit after reset");
	if (!result) {
		timing_run_frames(&timing, BEAUTY_GPU_TIMING_DELAY + 2);
		if (beauty_gpu_timing_samples(&timing, BEAUTY_GPU_PHASE_TOTAL) != 1 ||
		    beauty_gpu_timing_samples(&timing, BEAUTY_GPU_PHASE_FINAL) != 1)
			result = fail("GPU timing did not resume with one sample");
	}

	/* A sample submitted before the reset describes the old configuration.
	 * It must be retired without entering the history, then the next sample
	 * must record normally. */
	if (!result) {
		beauty_gpu_timing_reset(&timing);
		if (!timing_wait_for_submit(&timing)) {
			result = fail("GPU timing did not submit for the discard test");
		} else {
			beauty_gpu_timing_reset(&timing);
			timing_run_frames(&timing, BEAUTY_GPU_TIMING_DELAY + 2);
			if (beauty_gpu_timing_samples(&timing, BEAUTY_GPU_PHASE_TOTAL) != 0 ||
			    beauty_gpu_timing_valid(&timing, BEAUTY_GPU_PHASE_TOTAL)) {
				result = fail("GPU timing kept an in-flight sample after reset");
			} else if (!timing_wait_for_submit(&timing)) {
				result = fail(
					"GPU timing did not recover after discarding a sample");
			} else {
				timing_run_frames(&timing, BEAUTY_GPU_TIMING_DELAY + 2);
				if (beauty_gpu_timing_samples(&timing, BEAUTY_GPU_PHASE_TOTAL) != 1)
					result = fail("GPU timing did not record a sample "
						      "after recovery");
			}
		}
	}

	gs_texrender_end(render);
	beauty_gpu_timing_destroy(&timing);
	gs_texrender_destroy(render);
	obs_leave_graphics();
	return result;
}

static void set_test_defaults(obs_data_t *settings)
{
	obs_data_set_double(settings, "amount", 0.35);
	obs_data_set_double(settings, "radius", 6.0);
	obs_data_set_double(settings, "detail", 0.35);
	obs_data_set_bool(settings, "skin_detect", true);
	obs_data_set_double(settings, "skin_sensitivity", 0.50);
	obs_data_set_bool(settings, "mask_preview", false);
	obs_data_set_double(settings, "brightness", 0.0);
	obs_data_set_double(settings, "warmth", 0.0);
	obs_data_set_double(settings, "saturation", 0.0);
	obs_data_set_double(settings, "vibrance", 12.0);
	obs_data_set_double(settings, "tint", 0.0);
	obs_data_set_double(settings, "contrast", 6.0);
	obs_data_set_double(settings, "rosy", 0.15);
	obs_data_set_double(settings, "clarity", 0.10);
	obs_data_set_double(settings, "glow", 0.05);
	obs_data_set_double(settings, "even_tone", 0.0);
	obs_data_set_bool(settings, "face_aware", true);
	obs_data_set_bool(settings, "face_assist", false);
	obs_data_set_double(settings, "temporal_strength", 0.60);
	obs_data_set_double(settings, "teeth_whiten", 0.0);
	obs_data_set_double(settings, "eye_brighten", 0.0);
	obs_data_set_double(settings, "under_eye", 0.0);
	obs_data_set_bool(settings, "zone_preview", false);
	obs_data_set_bool(settings, "face_manual", false);
	obs_data_set_double(settings, "face_cx", 0.50);
	obs_data_set_double(settings, "face_cy", 0.50);
	obs_data_set_double(settings, "face_w", 0.375);
	obs_data_set_double(settings, "face_h", 0.722);
	obs_data_set_string(settings, "quality", "balanced");
	obs_data_set_bool(settings, "split_view", false);
	obs_data_set_double(settings, "opacity", 1.0);
}

static void set_neutral_processing(obs_data_t *settings)
{
	obs_data_set_double(settings, "amount", 0.0);
	obs_data_set_double(settings, "detail", 0.0);
	obs_data_set_double(settings, "brightness", 0.0);
	obs_data_set_double(settings, "warmth", 0.0);
	obs_data_set_double(settings, "saturation", 0.0);
	obs_data_set_double(settings, "vibrance", 0.0);
	obs_data_set_double(settings, "tint", 0.0);
	obs_data_set_double(settings, "contrast", 0.0);
	obs_data_set_double(settings, "rosy", 0.0);
	obs_data_set_double(settings, "clarity", 0.0);
	obs_data_set_double(settings, "glow", 0.0);
	obs_data_set_bool(settings, "split_view", false);
	obs_data_set_double(settings, "opacity", 1.0);
}

static obs_source_t *make_filter(const char *name, obs_data_t *settings)
{
	obs_source_t *filter = obs_source_create("beauty_filter", name, settings, NULL);
	if (settings)
		obs_data_release(settings);
	if (!source_valid(filter)) {
		if (filter)
			obs_source_release(filter);
		return NULL;
	}
	return filter;
}

int main(int argc, char **argv)
{
	if (argc < 3) {
		fprintf(stderr,
			"Usage: %s <plugin-binary> <module-data-dir> "
			"[image-source-binary] [image-source-data-dir]\n",
			argv[0]);
		return 2;
	}

	if (!obs_startup("en-US", NULL, NULL))
		return fail("obs_startup");

	/* libobs looks for its own effect files relative to the executable on
	 * Windows.  CI runs the test from the CMake build tree, so allow an
	 * explicit data directory instead of copying the OBS data tree. */
	const char *extra_data_path = getenv("OBS_BEAUTY_DATA_PATH");
	if (extra_data_path && *extra_data_path)
		obs_add_data_path(extra_data_path);

	struct obs_video_info ovi = {0};
#ifdef _WIN32
	ovi.graphics_module = "libobs-d3d11";
#else
	ovi.graphics_module = "libobs-opengl";
#endif
	ovi.fps_num = 30;
	ovi.fps_den = 1;
	ovi.base_width = 1280;
	ovi.base_height = 720;
	ovi.output_width = 1280;
	ovi.output_height = 720;
	ovi.output_format = VIDEO_FORMAT_BGRA;
	ovi.adapter = 0;
	ovi.gpu_conversion = true;
	ovi.colorspace = VIDEO_CS_709;
	ovi.range = VIDEO_RANGE_PARTIAL;
	ovi.scale_type = OBS_SCALE_BICUBIC;

	if (obs_reset_video(&ovi) != OBS_VIDEO_SUCCESS)
		return fail("obs_reset_video");

	if (test_gpu_timing() != 0)
		return 1;

	obs_register_source(&test_pattern_info);

	if (!load_module(argv[1], argv[2]))
		return 1;

	obs_data_t *filter_settings = obs_data_create();
	obs_source_t *filter =
		obs_source_create("beauty_filter", "beauty-filter-test", filter_settings, NULL);
	obs_data_release(filter_settings);
	if (!source_valid(filter)) {
		if (filter)
			obs_source_release(filter);
		return fail("filter creation / effect compilation");
	}

	/* The property page must expose the preset controls even without a
	 * camera attached.  This also catches missing locale-independent
	 * property names. */
	{
		obs_properties_t *props = obs_source_properties(filter);
		static const char *const required[] = {
			"preset",
			"preset_name",
			"preset_save",
			"preset_delete",
			"preset_reset",
			"preset_export",
			"preset_import",
			"preset_check",
			"preset_import_replace",
			"preset_export_path",
			"preset_import_path",
			"light_balance",
			"amount",
			"radius",
			"detail",
			"skin_detect",
			"skin_sensitivity",
			"mask_preview",
			"brightness",
			"warmth",
			"saturation",
			"vibrance",
			"tint",
			"contrast",
			"rosy",
			"even_tone",
			"clarity",
			"glow",
			"face_aware",
			"face_assist",
			"temporal_strength",
			"teeth_whiten",
			"eye_brighten",
			"under_eye",
			"zone_preview",
			"face_manual",
			"face_cx",
			"face_cy",
			"face_w",
			"face_h",
			"quality",
			"split_view",
			"split_layout",
			"opacity",
			"strength",
			"split_position",
			"anti_banding",
			"refresh_stats",
			"stats_info",
			"reset_smoothing",
			"reset_complexion",
			"reset_detail",
			"reset_face",
			"reset_advanced",
			"copy_diagnostics",
			"gpu_timing",
		};
		if (!props)
			return fail("filter properties");
		for (size_t i = 0; i < OBS_COUNTOF(required); i++) {
			if (!obs_properties_get(props, required[i])) {
				fprintf(stderr, "FAIL: missing property '%s'\n", required[i]);
				obs_properties_destroy(props);
				obs_source_release(filter);
				return 1;
			}
		}

		/* The preset controls must keep their historical relative order
		 * in the top-level property list.  The check is a subsequence
		 * match, not adjacency, because the status line may appear
		 * between the reset button and the preset-files group. */
		{
			static const char *const preset_order[] = {
				"preset",	 "preset_name",	     "preset_save",
				"preset_rename", "preset_duplicate", "preset_delete",
				"preset_sort",	 "preset_reset",     "preset_files_group",
			};
			size_t matched = 0;
			obs_property_t *property = obs_properties_first(props);

			while (property && matched < OBS_COUNTOF(preset_order)) {
				const char *name = obs_property_name(property);

				if (name && strcmp(name, preset_order[matched]) == 0)
					matched++;
				if (!obs_property_next(&property))
					break;
			}
			if (matched != OBS_COUNTOF(preset_order)) {
				fprintf(stderr,
					"FAIL: preset property order: missing '%s' after %zu "
					"matches\n",
					preset_order[matched], matched);
				obs_properties_destroy(props);
				obs_source_release(filter);
				return 1;
			}
		}
		obs_properties_destroy(props);
	}

	/* Defaults are part of the public scene contract: existing scenes and
	 * new filters must keep the original left/right split and the divider
	 * at 50%. */
	{
		obs_data_t *defaults = obs_source_get_settings(filter);
		if (!defaults) {
			obs_source_release(filter);
			return fail("filter settings");
		}
		if (strcmp(obs_data_get_string(defaults, "split_layout"), "left") != 0) {
			obs_data_release(defaults);
			obs_source_release(filter);
			return fail("split layout default is not left");
		}
		if (fabs(obs_data_get_double(defaults, "split_position") - 0.5) > 1e-6) {
			obs_data_release(defaults);
			obs_source_release(filter);
			return fail("split position default is not 0.5");
		}
		if (obs_data_get_bool(defaults, "split_view")) {
			obs_data_release(defaults);
			obs_source_release(filter);
			return fail("split view must default to off");
		}
		if (obs_data_get_bool(defaults, "face_assist")) {
			obs_data_release(defaults);
			obs_source_release(filter);
			return fail("face assist must default to off");
		}
		obs_data_release(defaults);
	}

	if (argc >= 5) {
		if (!load_module(argv[3], argv[4]))
			return 1;

		obs_data_t *color_settings = obs_data_create();
		obs_data_set_int(color_settings, "width", 1280);
		obs_data_set_int(color_settings, "height", 720);
		obs_data_set_int(color_settings, "color", 0xFF7896C8); /* skin tone */
		obs_source_t *color = obs_source_create("color_source", "beauty-color-test",
							color_settings, NULL);
		obs_data_release(color_settings);
		if (!source_valid(color)) {
			if (color)
				obs_source_release(color);
			return fail("color source creation");
		}

		uint8_t original[4];
		if (!render_center(color, 1280, 720, original)) {
			obs_source_release(color);
			return fail("render original source");
		}
		printf("center pixel RGBA (original):   %u %u %u %u\n", original[0], original[1],
		       original[2], original[3]);

		obs_source_filter_add(color, filter);

		uint8_t processed[4];
		if (!render_center(color, 1280, 720, processed)) {
			obs_source_release(color);
			return fail("render filter");
		}
		printf("center pixel RGBA (processed):  %u %u %u %u\n", processed[0], processed[1],
		       processed[2], processed[3]);

		if (!color_near(processed, 200, 150, 120, 8)) {
			obs_source_release(color);
			return fail("unexpected default filter output");
		}

		/*
		 * Use fresh filter instances for the remaining checks. OBS defers
		 * obs_source_update() for video sources until the next video tick,
		 * which this headless test does not run.
		 */
		obs_source_filter_remove(color, filter);
		obs_source_release(filter);

		/* Mask preview must be fully white on a flat skin-tone frame. */
		obs_data_t *mask_settings = obs_data_create();
		set_test_defaults(mask_settings);
		obs_data_set_bool(mask_settings, "mask_preview", true);
		obs_source_t *mask_filter = make_filter("beauty-mask-test", mask_settings);
		if (!mask_filter) {
			obs_source_release(color);
			return fail("mask filter creation");
		}

		obs_source_filter_add(color, mask_filter);

		uint8_t mask[4];
		if (!render_center(color, 1280, 720, mask)) {
			obs_source_release(color);
			obs_source_release(mask_filter);
			return fail("render skin mask preview");
		}
		printf("center pixel RGBA (skin mask):  %u %u %u %u\n", mask[0], mask[1], mask[2],
		       mask[3]);

		if (!color_near(mask, 255, 255, 255, 2)) {
			obs_source_release(color);
			obs_source_release(mask_filter);
			return fail("skin mask did not cover the test skin tone");
		}

		obs_source_filter_remove(color, mask_filter);
		obs_source_release(mask_filter);

		/* Opacity 0 must restore the original frame exactly (within rounding). */
		obs_data_t *opacity_settings = obs_data_create();
		set_test_defaults(opacity_settings);
		obs_data_set_double(opacity_settings, "opacity", 0.0);
		obs_source_t *opacity_filter = make_filter("beauty-opacity-test", opacity_settings);
		if (!opacity_filter) {
			obs_source_release(color);
			return fail("opacity filter creation");
		}

		obs_source_filter_add(color, opacity_filter);

		uint8_t transparent[4];
		if (!render_center(color, 1280, 720, transparent)) {
			obs_source_release(color);
			obs_source_release(opacity_filter);
			return fail("render opacity 0");
		}
		printf("center pixel RGBA (opacity 0):  %u %u %u %u\n", transparent[0],
		       transparent[1], transparent[2], transparent[3]);

		if (!color_near(transparent, original[0], original[1], original[2], 1)) {
			obs_source_release(color);
			obs_source_release(opacity_filter);
			return fail("opacity 0 did not restore the original frame");
		}

		obs_source_filter_remove(color, opacity_filter);
		obs_source_release(opacity_filter);

		/* ------------------------------------------------------------- */
		/* GPU timing: a diagnostic must keep rendering a valid frame    */
		/* and survive enough frames for its deferred query to be read.  */
		/* ------------------------------------------------------------- */
		obs_data_t *timing_settings = obs_data_create();
		set_test_defaults(timing_settings);
		obs_data_set_bool(timing_settings, "gpu_timing", true);
		obs_source_t *timing_filter =
			make_filter("beauty-gpu-timing-test", timing_settings);
		if (!timing_filter) {
			obs_source_release(color);
			return fail("GPU timing filter creation");
		}

		obs_source_filter_add(color, timing_filter);
		if (!render_frames(
			    color, 1280, 720,
			    (int)(BEAUTY_GPU_TIMING_INTERVAL + BEAUTY_GPU_TIMING_DELAY + 10))) {
			obs_source_filter_remove(color, timing_filter);
			obs_source_release(timing_filter);
			obs_source_release(color);
			return fail("render with GPU timing enabled");
		}

		uint8_t timed[4];
		if (!render_center(color, 1280, 720, timed)) {
			obs_source_filter_remove(color, timing_filter);
			obs_source_release(timing_filter);
			obs_source_release(color);
			return fail("render timed filter");
		}
		if (timed[3] < 250) {
			obs_source_filter_remove(color, timing_filter);
			obs_source_release(timing_filter);
			obs_source_release(color);
			return fail("GPU timing produced an invalid frame");
		}

		obs_source_filter_remove(color, timing_filter);
		obs_source_release(timing_filter);

#ifdef __linux__
		/* ------------------------------------------------------------- */
		/* Face Assist worker lifecycle: the detector is created on the  */
		/* render thread when Face Assist is enabled, kept across a      */
		/* toggle, and joined when the filter is destroyed.              */
		/* ------------------------------------------------------------- */
		{
			int base = stable_thread_count();
			const char *thread_failure = NULL;

			if (base < 0) {
				printf("SKIP: /proc/self/task is unavailable\n");
			} else {
				int enabled_count = base;
				obs_data_t *lazy_settings = obs_data_create();
				obs_source_t *lazy_filter;

				set_test_defaults(lazy_settings);
				obs_data_set_bool(lazy_settings, "face_assist", false);
				lazy_filter = make_filter("beauty-lazy-assist-test", lazy_settings);
				if (!lazy_filter) {
					obs_source_release(color);
					return fail("lazy face assist filter creation");
				}
				obs_source_filter_add(color, lazy_filter);

				if (!render_frames(color, 1280, 720, 10)) {
					thread_failure = "render without face assist";
				} else if (thread_count() != base) {
					thread_failure =
						"face assist created a worker while disabled";
				}

				if (!thread_failure) {
					obs_data_t *enable_settings = obs_data_create();

					set_test_defaults(enable_settings);
					obs_data_set_bool(enable_settings, "face_assist", true);
					obs_source_update(lazy_filter, enable_settings);
					obs_data_release(enable_settings);
					obs_source_video_tick(lazy_filter, 1.0f / 30.0f);

					if (!render_frames(color, 1280, 720, 20)) {
						thread_failure = "render with face assist enabled";
					} else {
						enabled_count = thread_count();
						if (beauty_face_detector_supported()) {
							if (enabled_count != base + 1)
								thread_failure =
									"face assist did not start "
									"exactly one worker";
						} else if (enabled_count != base) {
							thread_failure = "unsupported CPU started "
									 "a face assist worker";
						}
					}
				}

				if (!thread_failure) {
					obs_data_t *disable_settings = obs_data_create();

					set_test_defaults(disable_settings);
					obs_data_set_bool(disable_settings, "face_assist", false);
					obs_source_update(lazy_filter, disable_settings);
					obs_data_release(disable_settings);
					obs_source_video_tick(lazy_filter, 1.0f / 30.0f);

					if (!render_frames(color, 1280, 720, 10)) {
						thread_failure =
							"render after disabling face assist";
					} else if (thread_count() < enabled_count) {
						thread_failure =
							"face assist worker stopped when disabled";
					}
				}

				obs_source_filter_remove(color, lazy_filter);
				obs_source_release(lazy_filter);

				if (!thread_failure) {
					int attempt;

					for (attempt = 0; attempt < 50; attempt++) {
						if (thread_count() == base)
							break;
						sleep_ms(40);
					}
					if (thread_count() != base)
						thread_failure = "face assist worker did not stop "
								 "on destroy";
				}

				if (thread_failure) {
					obs_source_release(color);
					return fail(thread_failure);
				}
				printf("face assist worker lifecycle: base %d, enabled %d\n", base,
				       enabled_count);
			}
		}
#endif

		/* ------------------------------------------------------------- */
		/* Face Assist: the optional CPU detector must run without       */
		/* stalling or crashing even when the frame has no real face.    */
		/* Render enough frames for a detection tick and the staging map. */
		/* ------------------------------------------------------------- */
		obs_data_t *assist_settings = obs_data_create();
		set_test_defaults(assist_settings);
		obs_data_set_bool(assist_settings, "face_assist", true);
		obs_source_t *assist_filter = make_filter("beauty-assist-test", assist_settings);
		if (!assist_filter) {
			obs_source_release(color);
			return fail("face assist filter creation");
		}

		obs_source_filter_add(color, assist_filter);

		uint8_t assist_pixel[4] = {0, 0, 0, 0};
		for (int frame = 0; frame < 40; frame++) {
			if (!render_center(color, 1280, 720, assist_pixel)) {
				obs_source_filter_remove(color, assist_filter);
				obs_source_release(assist_filter);
				obs_source_release(color);
				return fail("render with face assist");
			}
		}
		printf("center pixel RGBA (face assist): %u %u %u %u\n", assist_pixel[0],
		       assist_pixel[1], assist_pixel[2], assist_pixel[3]);

		if (assist_pixel[3] < 250) {
			obs_source_filter_remove(color, assist_filter);
			obs_source_release(assist_filter);
			obs_source_release(color);
			return fail("face assist produced an invalid frame");
		}

		obs_source_filter_remove(color, assist_filter);
		obs_source_release(assist_filter);

		/* ------------------------------------------------------------- */
		/* Master intensity: 0 bypasses every effect, 1 keeps the full    */
		/* result, and the value is clamped on the way in                 */
		/* ------------------------------------------------------------- */
		uint8_t strength_off[4];
		uint8_t strength_full[4];

		for (int pass = 0; pass < 2; pass++) {
			obs_data_t *strength_settings = obs_data_create();
			set_test_defaults(strength_settings);
			obs_data_set_double(strength_settings, "amount", 1.0);
			obs_data_set_double(strength_settings, "radius", 24.0);
			obs_data_set_double(strength_settings, "brightness", 40.0);
			obs_data_set_double(strength_settings, "saturation", 30.0);
			obs_data_set_double(strength_settings, "light_balance", 0.0);
			obs_data_set_bool(strength_settings, "anti_banding", false);
			obs_data_set_double(strength_settings, "strength", pass == 0 ? 0.0 : 1.0);
			obs_source_t *strength_filter = make_filter(
				pass == 0 ? "beauty-strength-off" : "beauty-strength-full",
				strength_settings);
			if (!strength_filter) {
				obs_source_release(color);
				return fail("master intensity filter creation");
			}

			obs_source_filter_add(color, strength_filter);
			if (!render_center(color, 1280, 720,
					   pass == 0 ? strength_off : strength_full)) {
				obs_source_release(color);
				obs_source_release(strength_filter);
				return fail("render master intensity");
			}
			obs_source_filter_remove(color, strength_filter);
			obs_source_release(strength_filter);
		}
		printf("center pixel RGBA (strength 0): %u %u %u\n", strength_off[0],
		       strength_off[1], strength_off[2]);
		printf("center pixel RGBA (strength 1): %u %u %u\n", strength_full[0],
		       strength_full[1], strength_full[2]);

		if (!color_near(strength_off, original[0], original[1], original[2], 1)) {
			obs_source_release(color);
			return fail("master intensity 0 did not bypass the filter");
		}
		if (color_near(strength_full, original[0], original[1], original[2], 3)) {
			obs_source_release(color);
			return fail("master intensity 1 did not apply the filter");
		}

		/* ------------------------------------------------------------- */
		/* Split compare: the divider position decides which side is the  */
		/* untouched source                                               */
		/* ------------------------------------------------------------- */
		obs_data_t *split_settings = obs_data_create();
		set_test_defaults(split_settings);
		obs_data_set_double(split_settings, "brightness", 40.0);
		obs_data_set_double(split_settings, "light_balance", 0.0);
		obs_data_set_bool(split_settings, "anti_banding", false);
		obs_data_set_bool(split_settings, "split_view", true);
		obs_data_set_double(split_settings, "split_position", 0.25);
		obs_source_t *split_filter = make_filter("beauty-split-test", split_settings);
		if (!split_filter) {
			obs_source_release(color);
			return fail("split compare filter creation");
		}

		obs_source_filter_add(color, split_filter);

		uint8_t split_left[4];
		uint8_t split_right[4];
		if (!render_pixel(color, 1280, 720, 128, 360, split_left) ||
		    !render_pixel(color, 1280, 720, 768, 360, split_right)) {
			obs_source_release(color);
			obs_source_release(split_filter);
			return fail("render split compare");
		}
		printf("split compare RGBA left/right:  %u %u %u / %u %u %u\n", split_left[0],
		       split_left[1], split_left[2], split_right[0], split_right[1],
		       split_right[2]);

		if (!color_near(split_left, original[0], original[1], original[2], 1)) {
			obs_source_release(color);
			obs_source_release(split_filter);
			return fail("split compare did not keep the left side untouched");
		}
		if (split_right[2] <= original[2] + 3) {
			obs_source_release(color);
			obs_source_release(split_filter);
			return fail("split compare did not process the right side");
		}

		obs_source_filter_remove(color, split_filter);
		obs_source_release(split_filter);

		/* ------------------------------------------------------------- */
		/* Split layout: top/bottom, and the side that keeps the source   */
		/* ------------------------------------------------------------- */
		obs_data_t *hsplit_settings = obs_data_create();
		set_test_defaults(hsplit_settings);
		obs_data_set_double(hsplit_settings, "brightness", 40.0);
		obs_data_set_double(hsplit_settings, "light_balance", 0.0);
		obs_data_set_bool(hsplit_settings, "anti_banding", false);
		obs_data_set_bool(hsplit_settings, "split_view", true);
		obs_data_set_double(hsplit_settings, "split_position", 0.25);
		obs_data_set_string(hsplit_settings, "split_layout", "top");
		obs_source_t *hsplit_filter = make_filter("beauty-hsplit-test", hsplit_settings);
		if (!hsplit_filter) {
			obs_source_release(color);
			return fail("horizontal split filter creation");
		}
		obs_source_filter_add(color, hsplit_filter);

		uint8_t hsplit_top[4];
		uint8_t hsplit_bottom[4];
		if (!render_pixel(color, 1280, 720, 640, 90, hsplit_top) ||
		    !render_pixel(color, 1280, 720, 640, 630, hsplit_bottom)) {
			obs_source_release(color);
			obs_source_release(hsplit_filter);
			return fail("render horizontal split");
		}
		if (!color_near(hsplit_top, original[0], original[1], original[2], 1)) {
			obs_source_release(color);
			obs_source_release(hsplit_filter);
			return fail("top split did not keep the top side untouched");
		}
		if (hsplit_bottom[2] <= original[2] + 3) {
			obs_source_release(color);
			obs_source_release(hsplit_filter);
			return fail("top split did not process the bottom side");
		}
		obs_source_filter_remove(color, hsplit_filter);
		obs_source_release(hsplit_filter);

		obs_data_t *bsplit_settings = obs_data_create();
		set_test_defaults(bsplit_settings);
		obs_data_set_double(bsplit_settings, "brightness", 40.0);
		obs_data_set_double(bsplit_settings, "light_balance", 0.0);
		obs_data_set_bool(bsplit_settings, "anti_banding", false);
		obs_data_set_bool(bsplit_settings, "split_view", true);
		obs_data_set_double(bsplit_settings, "split_position", 0.25);
		obs_data_set_string(bsplit_settings, "split_layout", "bottom");
		obs_source_t *bsplit_filter = make_filter("beauty-bsplit-test", bsplit_settings);
		if (!bsplit_filter) {
			obs_source_release(color);
			return fail("bottom split filter creation");
		}
		obs_source_filter_add(color, bsplit_filter);

		if (!render_pixel(color, 1280, 720, 640, 90, hsplit_top) ||
		    !render_pixel(color, 1280, 720, 640, 630, hsplit_bottom)) {
			obs_source_release(color);
			obs_source_release(bsplit_filter);
			return fail("render bottom split");
		}
		if (hsplit_top[2] <= original[2] + 3) {
			obs_source_release(color);
			obs_source_release(bsplit_filter);
			return fail("bottom split did not process the top side");
		}
		if (!color_near(hsplit_bottom, original[0], original[1], original[2], 1)) {
			obs_source_release(color);
			obs_source_release(bsplit_filter);
			return fail("bottom split did not keep the bottom side untouched");
		}
		obs_source_filter_remove(color, bsplit_filter);
		obs_source_release(bsplit_filter);

		/* ------------------------------------------------------------- */
		/* Face zones: manual box + teeth/eye enhancement                 */
		/* ------------------------------------------------------------- */
		obs_data_t *pattern_sdr_settings = obs_data_create();
		obs_data_set_bool(pattern_sdr_settings, "hdr", false);
		obs_source_t *pattern = obs_source_create("beauty_test_pattern", "beauty-pattern",
							  pattern_sdr_settings, NULL);
		obs_data_release(pattern_sdr_settings);
		if (!source_valid(pattern)) {
			obs_source_release(color);
			return fail("pattern source creation");
		}

		uint8_t eye_before[4];
		uint8_t mouth_before[4];
		if (!render_pixel(pattern, 1280, 720, 550, 300, eye_before) ||
		    !render_pixel(pattern, 1280, 720, 640, 490, mouth_before)) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("render pattern reference pixels");
		}
		printf("pattern eye/mouth luma before:  %d / %d\n", luma8(eye_before),
		       luma8(mouth_before));

		obs_data_t *zone_settings = obs_data_create();
		set_test_defaults(zone_settings);
		set_neutral_processing(zone_settings);
		obs_data_set_bool(zone_settings, "face_aware", true);
		obs_data_set_bool(zone_settings, "face_manual", true);
		obs_data_set_double(zone_settings, "teeth_whiten", 1.0);
		obs_data_set_double(zone_settings, "eye_brighten", 1.0);
		obs_source_t *zone_filter = make_filter("beauty-face-zones", zone_settings);
		if (!zone_filter) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("face zone filter creation");
		}

		obs_source_filter_add(pattern, zone_filter);

		uint8_t eye_after[4];
		uint8_t mouth_after[4];
		if (!render_pixel(pattern, 1280, 720, 550, 300, eye_after) ||
		    !render_pixel(pattern, 1280, 720, 640, 490, mouth_after)) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(zone_filter);
			return fail("render face zone output");
		}
		printf("pattern eye/mouth luma after:   %d / %d\n", luma8(eye_after),
		       luma8(mouth_after));

		if (luma8(mouth_after) < luma8(mouth_before) + 6) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(zone_filter);
			return fail("teeth whitening did not brighten the mouth zone");
		}
		if (luma8(eye_after) < luma8(eye_before) + 15) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(zone_filter);
			return fail("eye brightening did not brighten the eye zone");
		}

		obs_source_filter_remove(pattern, zone_filter);
		obs_source_release(zone_filter);

		/* Zone preview must render the expected debug colours. */
		obs_data_t *preview_settings = obs_data_create();
		set_test_defaults(preview_settings);
		set_neutral_processing(preview_settings);
		obs_data_set_bool(preview_settings, "face_aware", true);
		obs_data_set_bool(preview_settings, "face_manual", true);
		obs_data_set_bool(preview_settings, "zone_preview", true);
		obs_source_t *preview_filter = make_filter("beauty-zone-preview", preview_settings);
		if (!preview_filter) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("zone preview filter creation");
		}

		obs_source_filter_add(pattern, preview_filter);

		uint8_t eye_preview[4];
		uint8_t mouth_preview[4];
		if (!render_pixel(pattern, 1280, 720, 550, 300, eye_preview) ||
		    !render_pixel(pattern, 1280, 720, 640, 490, mouth_preview)) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(preview_filter);
			return fail("render zone preview");
		}
		printf("zone preview eye RGBA:         %u %u %u %u\n", eye_preview[0],
		       eye_preview[1], eye_preview[2], eye_preview[3]);
		printf("zone preview mouth RGBA:       %u %u %u %u\n", mouth_preview[0],
		       mouth_preview[1], mouth_preview[2], mouth_preview[3]);

		if (!(eye_preview[2] > eye_preview[0] + 40)) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(preview_filter);
			return fail("eye zone preview is not blue");
		}
		if (!(mouth_preview[0] > 180 && mouth_preview[0] > mouth_preview[2] + 30)) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(preview_filter);
			return fail("mouth zone preview is not yellow");
		}

		obs_source_filter_remove(pattern, preview_filter);
		obs_source_release(preview_filter);

		/* ------------------------------------------------------------- */
		/* Under-eye correction: local lift inside the under-eye zone    */
		/* ------------------------------------------------------------- */
		uint8_t under_before[4];
		uint8_t under_reference_before[4];
		if (!render_pixel(pattern, 1280, 720, 550, 391, under_before) ||
		    !render_pixel(pattern, 1280, 720, 550, 460, under_reference_before)) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("render under-eye reference pixels");
		}

		obs_data_t *under_settings = obs_data_create();
		set_test_defaults(under_settings);
		set_neutral_processing(under_settings);
		obs_data_set_bool(under_settings, "face_aware", true);
		obs_data_set_bool(under_settings, "face_manual", true);
		obs_data_set_double(under_settings, "under_eye", 1.0);
		obs_source_t *under_filter = make_filter("beauty-under-eye", under_settings);
		if (!under_filter) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("under-eye filter creation");
		}

		obs_source_filter_add(pattern, under_filter);

		uint8_t under_after[4];
		uint8_t under_reference_after[4];
		if (!render_pixel(pattern, 1280, 720, 550, 391, under_after) ||
		    !render_pixel(pattern, 1280, 720, 550, 460, under_reference_after)) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(under_filter);
			return fail("render under-eye output");
		}
		printf("under-eye luma before/after:    %d / %d\n", luma8(under_before),
		       luma8(under_after));

		if (luma8(under_after) < luma8(under_before) + 2) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(under_filter);
			return fail("under-eye correction did not brighten the zone");
		}
		if (abs_int(luma8(under_reference_after) - luma8(under_reference_before)) > 2) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(under_filter);
			return fail("under-eye correction leaked outside its zone");
		}

		obs_source_filter_remove(pattern, under_filter);
		obs_source_release(under_filter);

		/* ------------------------------------------------------------- */
		/* Even skin tone: chroma detail must drop, luma detail stays    */
		/* ------------------------------------------------------------- */
		obs_data_t *chroma_settings = obs_data_create();
		obs_data_set_bool(chroma_settings, "hdr", false);
		obs_data_set_bool(chroma_settings, "chroma", true);
		obs_source_t *chroma = obs_source_create("beauty_test_pattern", "beauty-chroma",
							 chroma_settings, NULL);
		obs_data_release(chroma_settings);
		if (!source_valid(chroma)) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("chroma pattern source creation");
		}

		uint8_t chroma_a[4];
		uint8_t chroma_b[4];
		if (!render_pixel(chroma, 1280, 720, 405, 560, chroma_a) ||
		    !render_pixel(chroma, 1280, 720, 415, 560, chroma_b)) {
			obs_source_release(chroma);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("render chroma reference pixels");
		}
		const int chroma_before = abs_int(rg_chroma(chroma_a) - rg_chroma(chroma_b));
		const int luma_before = abs_int(luma8(chroma_a) - luma8(chroma_b));
		printf("chroma contrast before:         %d (luma %d)\n", chroma_before,
		       luma_before);

		if (chroma_before < 30) {
			obs_source_release(chroma);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("chroma pattern did not produce enough contrast");
		}

		obs_data_t *tone_settings = obs_data_create();
		set_test_defaults(tone_settings);
		obs_data_set_double(tone_settings, "amount", 1.0);
		obs_data_set_double(tone_settings, "radius", 12.0);
		obs_data_set_double(tone_settings, "detail", 0.70);
		obs_data_set_bool(tone_settings, "skin_detect", false);
		obs_data_set_bool(tone_settings, "face_aware", false);
		obs_data_set_bool(tone_settings, "anti_banding", false);
		obs_data_set_double(tone_settings, "temporal_strength", 0.0);
		obs_data_set_double(tone_settings, "light_balance", 0.0);
		obs_data_set_double(tone_settings, "rosy", 0.0);
		obs_data_set_double(tone_settings, "clarity", 0.0);
		obs_data_set_double(tone_settings, "glow", 0.0);
		obs_data_set_double(tone_settings, "even_tone", 0.0);
		obs_source_t *tone_off = make_filter("beauty-tone-off", tone_settings);
		if (!tone_off) {
			obs_source_release(chroma);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("even-tone off filter creation");
		}

		obs_source_filter_add(chroma, tone_off);
		uint8_t tone_a0[4];
		uint8_t tone_b0[4];
		if (!render_pixel(chroma, 1280, 720, 405, 560, tone_a0) ||
		    !render_pixel(chroma, 1280, 720, 415, 560, tone_b0)) {
			obs_source_release(chroma);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(tone_off);
			return fail("render even-tone off");
		}
		const int chroma_off = abs_int(rg_chroma(tone_a0) - rg_chroma(tone_b0));
		const int luma_off = abs_int(luma8(tone_a0) - luma8(tone_b0));
		obs_source_filter_remove(chroma, tone_off);
		obs_source_release(tone_off);

		obs_data_t *tone_on_settings = obs_data_create();
		set_test_defaults(tone_on_settings);
		obs_data_set_double(tone_on_settings, "amount", 1.0);
		obs_data_set_double(tone_on_settings, "radius", 12.0);
		obs_data_set_double(tone_on_settings, "detail", 0.70);
		obs_data_set_bool(tone_on_settings, "skin_detect", false);
		obs_data_set_bool(tone_on_settings, "face_aware", false);
		obs_data_set_bool(tone_on_settings, "anti_banding", false);
		obs_data_set_double(tone_on_settings, "temporal_strength", 0.0);
		obs_data_set_double(tone_on_settings, "light_balance", 0.0);
		obs_data_set_double(tone_on_settings, "rosy", 0.0);
		obs_data_set_double(tone_on_settings, "clarity", 0.0);
		obs_data_set_double(tone_on_settings, "glow", 0.0);
		obs_data_set_double(tone_on_settings, "even_tone", 1.0);
		obs_source_t *tone_on = make_filter("beauty-tone-on", tone_on_settings);
		if (!tone_on) {
			obs_source_release(chroma);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("even-tone on filter creation");
		}

		obs_source_filter_add(chroma, tone_on);
		uint8_t tone_a1[4];
		uint8_t tone_b1[4];
		if (!render_pixel(chroma, 1280, 720, 405, 560, tone_a1) ||
		    !render_pixel(chroma, 1280, 720, 415, 560, tone_b1)) {
			obs_source_release(chroma);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(tone_on);
			return fail("render even-tone on");
		}
		const int chroma_on = abs_int(rg_chroma(tone_a1) - rg_chroma(tone_b1));
		const int luma_on = abs_int(luma8(tone_a1) - luma8(tone_b1));
		printf("chroma contrast off/on:         %d / %d (luma %d / %d)\n", chroma_off,
		       chroma_on, luma_off, luma_on);

		int tone_status = 0;
		if (chroma_on * 2 > chroma_off)
			tone_status = fail("even skin tone did not reduce chroma contrast");
		else if (luma_on * 10 < luma_off * 6)
			tone_status = fail("even skin tone removed too much luma detail");

		obs_source_filter_remove(chroma, tone_on);
		obs_source_release(tone_on);
		obs_source_release(chroma);
		if (tone_status)
			return tone_status;

		/* ------------------------------------------------------------- */
		/* Detail preservation: frequency separation must remove the     */
		/* stripe texture while leaving the overall tone intact          */
		/* ------------------------------------------------------------- */
		obs_data_t *texture_settings = obs_data_create();
		obs_data_set_bool(texture_settings, "hdr", false);
		obs_data_set_bool(texture_settings, "textured", true);
		obs_source_t *texture = obs_source_create("beauty_test_pattern", "beauty-texture",
							  texture_settings, NULL);
		obs_data_release(texture_settings);
		if (!source_valid(texture)) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("textured pattern source creation");
		}

		uint8_t stripe_a[4];
		uint8_t stripe_b[4];
		if (!render_pixel(texture, 1280, 720, 405, 200, stripe_a) ||
		    !render_pixel(texture, 1280, 720, 415, 200, stripe_b)) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("render textured reference pixels");
		}
		const int contrast_before = abs_int(luma8(stripe_a) - luma8(stripe_b));
		printf("texture stripe contrast before: %d (%d vs %d)\n", contrast_before,
		       luma8(stripe_a), luma8(stripe_b));

		if (contrast_before < 6) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("textured pattern did not produce stripe contrast");
		}

		obs_data_t *smooth_settings = obs_data_create();
		set_test_defaults(smooth_settings);
		obs_data_set_double(smooth_settings, "amount", 1.0);
		obs_data_set_double(smooth_settings, "radius", 24.0);
		obs_data_set_double(smooth_settings, "detail", 0.0);
		obs_data_set_bool(smooth_settings, "skin_detect", true);
		obs_data_set_bool(smooth_settings, "face_aware", false);
		obs_data_set_bool(smooth_settings, "anti_banding", false);
		obs_data_set_double(smooth_settings, "temporal_strength", 0.0);
		obs_data_set_double(smooth_settings, "rosy", 0.0);
		obs_data_set_double(smooth_settings, "clarity", 0.0);
		obs_data_set_double(smooth_settings, "glow", 0.0);
		obs_source_t *smooth_filter = make_filter("beauty-texture-smooth", smooth_settings);
		if (!smooth_filter) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("texture smoothing filter creation");
		}

		obs_source_filter_add(texture, smooth_filter);

		uint8_t smooth_a[4];
		uint8_t smooth_b[4];
		if (!render_pixel(texture, 1280, 720, 405, 200, smooth_a) ||
		    !render_pixel(texture, 1280, 720, 415, 200, smooth_b)) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(smooth_filter);
			return fail("render smoothed texture pixels");
		}
		const int contrast_after = abs_int(luma8(smooth_a) - luma8(smooth_b));
		printf("texture stripe contrast after:  %d (%d vs %d)\n", contrast_after,
		       luma8(smooth_a), luma8(smooth_b));

		if (contrast_after * 100 > contrast_before * 55) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(smooth_filter);
			return fail("frequency separation did not smooth textured skin");
		}

		obs_source_filter_remove(texture, smooth_filter);
		obs_source_release(smooth_filter);

		/* The detail control must bring the stripe texture back, which
		 * proves the smoothing is detail-aware rather than a plain blur
		 * applied to every pixel. */
		obs_data_t *detail_settings = obs_data_create();
		set_test_defaults(detail_settings);
		obs_data_set_double(detail_settings, "amount", 1.0);
		obs_data_set_double(detail_settings, "radius", 24.0);
		obs_data_set_double(detail_settings, "detail", 0.90);
		obs_data_set_bool(detail_settings, "skin_detect", true);
		obs_data_set_bool(detail_settings, "face_aware", false);
		obs_data_set_bool(detail_settings, "anti_banding", false);
		obs_data_set_double(detail_settings, "temporal_strength", 0.0);
		obs_data_set_double(detail_settings, "rosy", 0.0);
		obs_data_set_double(detail_settings, "clarity", 0.0);
		obs_data_set_double(detail_settings, "glow", 0.0);
		obs_source_t *detail_filter = make_filter("beauty-texture-detail", detail_settings);
		if (!detail_filter) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("texture detail filter creation");
		}

		obs_source_filter_add(texture, detail_filter);

		uint8_t detail_a[4];
		uint8_t detail_b[4];
		if (!render_pixel(texture, 1280, 720, 405, 200, detail_a) ||
		    !render_pixel(texture, 1280, 720, 415, 200, detail_b)) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(detail_filter);
			return fail("render detailed texture pixels");
		}
		const int contrast_detail = abs_int(luma8(detail_a) - luma8(detail_b));
		printf("texture stripe contrast detail: %d (%d vs %d)\n", contrast_detail,
		       luma8(detail_a), luma8(detail_b));

		if (contrast_detail < contrast_after + 3) {
			obs_source_release(texture);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(detail_filter);
			return fail("detail control did not preserve skin texture");
		}

		obs_source_filter_remove(texture, detail_filter);
		obs_source_release(detail_filter);
		obs_source_release(texture);

		/* ------------------------------------------------------------- */
		/* Auto light balance: after the readback tick, a bright skin     */
		/* frame must be pulled down when the control is at maximum.      */
		/* ------------------------------------------------------------- */
		obs_data_t *balance_settings = obs_data_create();
		set_test_defaults(balance_settings);
		set_neutral_processing(balance_settings);
		obs_data_set_bool(balance_settings, "skin_detect", false);
		obs_data_set_bool(balance_settings, "face_aware", false);
		obs_data_set_bool(balance_settings, "anti_banding", false);
		obs_data_set_double(balance_settings, "light_balance", 1.0);
		obs_source_t *balance_filter =
			make_filter("beauty-light-balance", balance_settings);
		if (!balance_filter) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("light balance filter creation");
		}

		obs_source_filter_add(color, balance_filter);

		uint8_t balanced[4] = {0};
		for (int i = 0; i < 8; i++) {
			if (!render_center(color, 1280, 720, balanced)) {
				obs_source_release(pattern);
				obs_source_release(color);
				obs_source_release(balance_filter);
				return fail("render light balance frame");
			}
		}
		printf("light balance luma:            %d -> %d\n", luma8(original),
		       luma8(balanced));
		if (luma8(balanced) >= luma8(original) - 8) {
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(balance_filter);
			return fail("auto light balance did not reduce a bright frame");
		}

		/* A dark frame must be lifted just as reliably: the measurement
		 * rides in the mask pass now, and a regression there would make
		 * the gain collapse to the 2.5x clamp or to zero. */
		obs_data_t *dark_settings = obs_data_create();
		obs_data_set_int(dark_settings, "width", 1280);
		obs_data_set_int(dark_settings, "height", 720);
		obs_data_set_int(dark_settings, "color", 0xFF30405A); /* dark skin */
		obs_source_t *dark =
			obs_source_create("color_source", "beauty-dark-test", dark_settings, NULL);
		obs_data_release(dark_settings);
		if (!source_valid(dark)) {
			obs_source_release(color);
			obs_source_release(balance_filter);
			return fail("dark color source creation");
		}

		uint8_t dark_before[4] = {0};
		if (!render_center(dark, 1280, 720, dark_before)) {
			obs_source_release(dark);
			obs_source_release(color);
			obs_source_release(balance_filter);
			return fail("render dark frame");
		}

		obs_source_filter_add(dark, balance_filter);

		uint8_t dark_after[4] = {0};
		for (int i = 0; i < 30; i++) {
			if (!render_center(dark, 1280, 720, dark_after)) {
				obs_source_release(dark);
				obs_source_release(color);
				obs_source_release(balance_filter);
				return fail("render dark balanced frame");
			}
		}
		printf("light balance dark luma:       %d -> %d\n", luma8(dark_before),
		       luma8(dark_after));
		if (luma8(dark_after) <= luma8(dark_before) + 12) {
			obs_source_release(dark);
			obs_source_release(color);
			obs_source_release(balance_filter);
			return fail("auto light balance did not lift a dark frame");
		}

		obs_source_filter_remove(dark, balance_filter);
		obs_source_release(dark);

		obs_source_filter_remove(color, balance_filter);
		obs_source_release(balance_filter);

		/* ------------------------------------------------------------- */
		/* HDR: Rec.709 extended must be processed, not bypassed          */
		/* ------------------------------------------------------------- */
		obs_data_t *pattern_hdr_settings = obs_data_create();
		obs_data_set_bool(pattern_hdr_settings, "hdr", true);
		obs_source_t *hdr_pattern = obs_source_create(
			"beauty_test_pattern", "beauty-pattern-hdr", pattern_hdr_settings, NULL);
		obs_data_release(pattern_hdr_settings);
		if (!source_valid(hdr_pattern)) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("HDR pattern source creation");
		}

		float hdr_before[4];
		if (!render_pixel_hdr(hdr_pattern, 1280, 720, 640, 360, GS_CS_709_EXTENDED,
				      hdr_before)) {
			obs_source_release(hdr_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("render HDR reference pixel");
		}
		printf("HDR pixel before filter:       %.3f %.3f %.3f %.3f\n", hdr_before[0],
		       hdr_before[1], hdr_before[2], hdr_before[3]);

		obs_data_t *hdr_settings = obs_data_create();
		set_test_defaults(hdr_settings);
		set_neutral_processing(hdr_settings);
		obs_data_set_bool(hdr_settings, "skin_detect", false);
		obs_data_set_bool(hdr_settings, "face_aware", false);
		obs_data_set_double(hdr_settings, "rosy", 1.0);
		obs_source_t *hdr_filter = make_filter("beauty-hdr", hdr_settings);
		if (!hdr_filter) {
			obs_source_release(hdr_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("HDR filter creation");
		}

		obs_source_filter_add(hdr_pattern, hdr_filter);

		float hdr_after[4];
		if (!render_pixel_hdr(hdr_pattern, 1280, 720, 640, 360, GS_CS_709_EXTENDED,
				      hdr_after)) {
			obs_source_release(hdr_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(hdr_filter);
			return fail("render filtered HDR pixel");
		}
		printf("HDR pixel after filter:        %.3f %.3f %.3f %.3f\n", hdr_after[0],
		       hdr_after[1], hdr_after[2], hdr_after[3]);

		if (!(hdr_after[0] > 1.5f)) {
			obs_source_release(hdr_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(hdr_filter);
			return fail("HDR highlight was clipped below SDR white");
		}
		if (!(hdr_after[0] > hdr_before[0] + 0.05f)) {
			obs_source_release(hdr_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(hdr_filter);
			return fail("HDR source was bypassed instead of filtered");
		}

		obs_source_filter_remove(hdr_pattern, hdr_filter);
		obs_source_release(hdr_filter);
		obs_source_release(hdr_pattern);

		/* ------------------------------------------------------------- */
		/* HDR: scRGB uses 80-nit units; the filter must keep that scale  */
		/* ------------------------------------------------------------- */
		obs_data_t *pattern_scrgb_settings = obs_data_create();
		obs_data_set_int(pattern_scrgb_settings, "space", GS_CS_709_SCRGB);
		obs_source_t *scrgb_pattern =
			obs_source_create("beauty_test_pattern", "beauty-pattern-scrgb",
					  pattern_scrgb_settings, NULL);
		obs_data_release(pattern_scrgb_settings);
		if (!source_valid(scrgb_pattern)) {
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("scRGB pattern source creation");
		}

		float scrgb_before[4];
		if (!render_pixel_hdr(scrgb_pattern, 1280, 720, 640, 360, GS_CS_709_SCRGB,
				      scrgb_before)) {
			obs_source_release(scrgb_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("render scRGB reference pixel");
		}
		printf("scRGB pixel before filter:     %.3f %.3f %.3f %.3f\n", scrgb_before[0],
		       scrgb_before[1], scrgb_before[2], scrgb_before[3]);

		obs_data_t *scrgb_settings = obs_data_create();
		set_test_defaults(scrgb_settings);
		set_neutral_processing(scrgb_settings);
		obs_data_set_bool(scrgb_settings, "skin_detect", false);
		obs_data_set_bool(scrgb_settings, "face_aware", false);
		obs_data_set_double(scrgb_settings, "rosy", 1.0);
		obs_source_t *scrgb_filter = make_filter("beauty-scrgb", scrgb_settings);
		if (!scrgb_filter) {
			obs_source_release(scrgb_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			return fail("scRGB filter creation");
		}

		obs_source_filter_add(scrgb_pattern, scrgb_filter);

		float scrgb_after[4];
		if (!render_pixel_hdr(scrgb_pattern, 1280, 720, 640, 360, GS_CS_709_SCRGB,
				      scrgb_after)) {
			obs_source_release(scrgb_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(scrgb_filter);
			return fail("render filtered scRGB pixel");
		}
		printf("scRGB pixel after filter:      %.3f %.3f %.3f %.3f\n", scrgb_after[0],
		       scrgb_after[1], scrgb_after[2], scrgb_after[3]);

		if (!(scrgb_after[0] > 1.5f)) {
			obs_source_release(scrgb_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(scrgb_filter);
			return fail("scRGB highlight was clipped below SDR white");
		}
		if (!(scrgb_after[0] > scrgb_before[0] + 0.05f)) {
			obs_source_release(scrgb_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(scrgb_filter);
			return fail("scRGB source was bypassed instead of filtered");
		}
		/* A missing hdr_scale on the working colour shows up as a large
		 * output boost (1 / hdr_scale); the upper bound catches it. */
		if (!(scrgb_after[0] < scrgb_before[0] * 1.5f)) {
			obs_source_release(scrgb_pattern);
			obs_source_release(pattern);
			obs_source_release(color);
			obs_source_release(scrgb_filter);
			return fail("scRGB output has an incorrect HDR scale");
		}

		obs_source_filter_remove(scrgb_pattern, scrgb_filter);
		obs_source_release(scrgb_filter);
		obs_source_release(scrgb_pattern);
		obs_source_release(pattern);
		obs_source_release(color);
	} else {
		obs_source_release(filter);
	}

	printf("OK: module loaded, filter created, effect compiled");
	if (argc >= 5)
		printf(", filter rendered, mask/opacity/face zones/face assist/"
		       "texture/even tone/under-eye/light balance/master "
		       "intensity/split compare/HDR verified");
	printf("\n");

	obs_shutdown();
	return 0;
}
