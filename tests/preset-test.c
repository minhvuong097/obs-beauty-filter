/*
 * Unit test for the built-in starting presets.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "beauty-custom-presets.h"
#include "beauty-presets.h"
#include "beauty-settings.h"

#include <obs.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void expect(bool condition, const char *message)
{
	if (!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		failures++;
	}
}

static bool close_enough(double actual, double expected)
{
	return fabs(actual - expected) < 1e-9;
}

static void expect_double(obs_data_t *settings, const char *key, double expected,
			  const char *message)
{
	const double actual = obs_data_get_double(settings, key);

	if (!close_enough(actual, expected)) {
		fprintf(stderr, "FAIL: %s (%s = %.6f, expected %.6f)\n", message, key, actual,
			expected);
		failures++;
	}
}

static bool quality_valid(const char *quality)
{
	return quality && (strcmp(quality, "fast") == 0 || strcmp(quality, "balanced") == 0 ||
			   strcmp(quality, "high") == 0);
}

static bool same_quality(const char *a, const char *b)
{
	return a && b && strcmp(a, b) == 0;
}

static void check_table(void)
{
	const size_t count = beauty_preset_count();
	size_t i;
	size_t j;

	expect(count == 8, "expected exactly 8 built-in presets");
	expect(beauty_preset_at(count) == NULL, "preset_at past the end must return NULL");

	for (i = 0; i < count; i++) {
		const struct beauty_preset *preset = beauty_preset_at(i);

		expect(preset != NULL, "preset_at(index) must return a preset");
		if (!preset)
			continue;

		expect(preset->id && *preset->id, "preset id must not be empty");
		expect(beauty_preset_find(preset->id) == preset,
		       "find(id) must return the same table entry");

		expect(preset->amount >= 0.0 && preset->amount <= 1.0, "amount out of range");
		expect(preset->radius >= 0.0 && preset->radius <= 24.0, "radius out of range");
		expect(preset->detail >= 0.0 && preset->detail <= 1.0, "detail out of range");
		expect(preset->skin_sensitivity >= 0.0 && preset->skin_sensitivity <= 1.0,
		       "skin sensitivity out of range");
		expect(preset->brightness >= -50.0 && preset->brightness <= 50.0,
		       "brightness out of range");
		expect(preset->warmth >= -50.0 && preset->warmth <= 50.0, "warmth out of range");
		expect(preset->saturation >= -50.0 && preset->saturation <= 50.0,
		       "saturation out of range");
		expect(preset->vibrance >= -50.0 && preset->vibrance <= 50.0,
		       "vibrance out of range");
		expect(preset->tint >= -50.0 && preset->tint <= 50.0, "tint out of range");
		expect(preset->contrast >= -50.0 && preset->contrast <= 50.0,
		       "contrast out of range");
		expect(preset->rosy >= 0.0 && preset->rosy <= 1.0, "rosy out of range");
		expect(preset->clarity >= 0.0 && preset->clarity <= 1.0, "clarity out of range");
		expect(preset->glow >= 0.0 && preset->glow <= 1.0, "glow out of range");
		expect(preset->light_balance >= 0.0 && preset->light_balance <= 1.0,
		       "light balance out of range");
		expect(preset->even_tone >= 0.0 && preset->even_tone <= 1.0,
		       "even tone out of range");
		expect(preset->temporal >= 0.0 && preset->temporal <= 1.0,
		       "temporal strength out of range");
		expect(preset->teeth >= 0.0 && preset->teeth <= 1.0, "teeth out of range");
		expect(preset->eyes >= 0.0 && preset->eyes <= 1.0, "eyes out of range");
		expect(preset->under_eye >= 0.0 && preset->under_eye <= 1.0,
		       "under-eye out of range");
		expect(quality_valid(preset->quality), "unknown quality value");

		for (j = i + 1; j < count; j++) {
			const struct beauty_preset *other = beauty_preset_at(j);

			expect(other && strcmp(preset->id, other->id) != 0,
			       "preset ids must be unique");
		}
	}
}

static void check_lookup(void)
{
	expect(beauty_preset_find(NULL) == NULL, "NULL id must be custom");
	expect(beauty_preset_find("") == NULL, "empty id must be custom");
	expect(beauty_preset_find("custom") == NULL, "custom must have no preset entry");
	expect(beauty_preset_find("does-not-exist") == NULL, "unknown id must be rejected");
	expect(beauty_preset_find("natural") != NULL, "natural preset must exist");
	expect(beauty_preset_find("cinema") != NULL, "cinema preset must exist");

	expect(beauty_preset_is_custom_id("custom:Look"), "custom:Look must be a custom id");
	expect(!beauty_preset_is_custom_id("custom"), "bare custom must not be a custom id");
	expect(!beauty_preset_is_custom_id("custom:"), "empty custom name must be rejected");
	expect(strcmp(beauty_preset_custom_name("custom:Look"), "Look") == 0,
	       "custom name must be extracted");
	expect(beauty_preset_custom_name("natural") == NULL,
	       "built-in id must not yield a custom name");
}

static void check_apply(void)
{
	const struct beauty_preset *cinema = beauty_preset_find("cinema");
	obs_data_t *settings = obs_data_create();

	expect(cinema != NULL, "cinema preset must exist");
	if (!cinema || !settings) {
		if (settings)
			obs_data_release(settings);
		return;
	}

	obs_data_set_string(settings, S_PRESET, "custom");
	beauty_preset_apply(settings, cinema);

	expect_double(settings, S_AMOUNT, cinema->amount, "apply amount");
	expect_double(settings, S_RADIUS, cinema->radius, "apply radius");
	expect_double(settings, S_DETAIL, cinema->detail, "apply detail");
	expect_double(settings, S_SKIN_SENSITIVITY, cinema->skin_sensitivity,
		      "apply skin sensitivity");
	expect_double(settings, S_BRIGHTNESS, cinema->brightness, "apply brightness");
	expect_double(settings, S_WARMTH, cinema->warmth, "apply warmth");
	expect_double(settings, S_SATURATION, cinema->saturation, "apply saturation");
	expect_double(settings, S_VIBRANCE, cinema->vibrance, "apply vibrance");
	expect_double(settings, S_TINT, cinema->tint, "apply tint");
	expect_double(settings, S_CONTRAST, cinema->contrast, "apply contrast");
	expect_double(settings, S_ROSY, cinema->rosy, "apply rosy");
	expect_double(settings, S_CLARITY, cinema->clarity, "apply clarity");
	expect_double(settings, S_GLOW, cinema->glow, "apply glow");
	expect_double(settings, S_LIGHT_BALANCE, cinema->light_balance, "apply light balance");
	expect_double(settings, S_EVEN_TONE, cinema->even_tone, "apply even tone");
	expect(obs_data_get_bool(settings, S_FACE_AWARE) == cinema->face_aware, "apply face-aware");
	expect_double(settings, S_TEMPORAL, cinema->temporal, "apply temporal");
	expect_double(settings, S_TEETH, cinema->teeth, "apply teeth");
	expect_double(settings, S_EYES, cinema->eyes, "apply eyes");
	expect_double(settings, S_UNDER_EYE, cinema->under_eye, "apply under-eye");
	expect(same_quality(obs_data_get_string(settings, S_QUALITY), cinema->quality),
	       "apply quality");
	expect(obs_data_get_bool(settings, S_ANTI_BANDING) == cinema->anti_banding,
	       "apply anti-banding");

	/* The preset key is owned by the property callback, not by apply(). */
	expect(strcmp(obs_data_get_string(settings, S_PRESET), "custom") == 0,
	       "apply must not overwrite the preset selection");

	obs_data_release(settings);
}

static void check_default_preset(void)
{
	const struct beauty_preset *preset = beauty_preset_find("default");
	obs_data_t *settings = obs_data_create();

	expect(preset != NULL, "default preset must exist");
	if (!preset || !settings) {
		if (settings)
			obs_data_release(settings);
		return;
	}

	beauty_preset_apply(settings, preset);

	/* Keep this in sync with beauty_defaults() in src/beauty-filter.c. */
	expect_double(settings, S_AMOUNT, 0.35, "default amount");
	expect_double(settings, S_RADIUS, 6.0, "default radius");
	expect_double(settings, S_DETAIL, 0.35, "default detail");
	expect_double(settings, S_SKIN_SENSITIVITY, 0.50, "default skin sensitivity");
	expect_double(settings, S_BRIGHTNESS, 0.0, "default brightness");
	expect_double(settings, S_WARMTH, 0.0, "default warmth");
	expect_double(settings, S_SATURATION, 0.0, "default saturation");
	expect_double(settings, S_VIBRANCE, 12.0, "default vibrance");
	expect_double(settings, S_TINT, 0.0, "default tint");
	expect_double(settings, S_CONTRAST, 6.0, "default contrast");
	expect_double(settings, S_ROSY, 0.15, "default rosy");
	expect_double(settings, S_CLARITY, 0.10, "default clarity");
	expect_double(settings, S_GLOW, 0.05, "default glow");
	expect_double(settings, S_LIGHT_BALANCE, 0.35, "default light balance");
	expect_double(settings, S_EVEN_TONE, 0.0, "default even tone");
	expect(obs_data_get_bool(settings, S_FACE_AWARE), "default face-aware");
	expect_double(settings, S_TEMPORAL, 0.60, "default temporal");
	expect_double(settings, S_TEETH, 0.0, "default teeth");
	expect_double(settings, S_EYES, 0.0, "default eyes");
	expect_double(settings, S_UNDER_EYE, 0.0, "default under-eye");
	expect(same_quality(obs_data_get_string(settings, S_QUALITY), "balanced"),
	       "default quality");
	expect(obs_data_get_bool(settings, S_ANTI_BANDING), "default anti-banding");

	obs_data_release(settings);
}

static void check_null_arguments(void)
{
	const struct beauty_preset *preset = beauty_preset_find("natural");
	obs_data_t *settings = obs_data_create();

	if (!settings)
		return;

	obs_data_set_double(settings, S_AMOUNT, 0.42);
	beauty_preset_apply(NULL, preset);
	beauty_preset_apply(settings, NULL);

	expect_double(settings, S_AMOUNT, 0.42, "NULL arguments must leave settings alone");
	obs_data_release(settings);
}

static void set_custom_path(const char *path)
{
#ifdef _WIN32
	_putenv_s("OBS_BEAUTY_CUSTOM_PRESET_PATH", path);
#else
	setenv("OBS_BEAUTY_CUSTOM_PRESET_PATH", path, 1);
#endif
}

static void check_custom_presets(void)
{
	const char *path = "beauty-custom-preset-test.json";
	const char *backup = "beauty-custom-preset-test.json.bak";
	const char *temp = "beauty-custom-preset-test.json.tmp";
	const struct beauty_preset *cinema = beauty_preset_find("cinema");
	char name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	char long_name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 2];
	size_t index = 99;
	obs_data_t *settings;
	obs_data_t *applied;

	remove(path);
	remove(backup);
	remove(temp);
	set_custom_path(path);
	beauty_custom_presets_reload();

	expect(beauty_custom_preset_count() == 0, "custom preset store must start empty");
	expect(!beauty_custom_preset_name_normalise(NULL, name, sizeof(name)),
	       "NULL custom name must be rejected");
	expect(!beauty_custom_preset_name_normalise("", name, sizeof(name)),
	       "empty custom name must be rejected");
	expect(!beauty_custom_preset_name_normalise("   ", name, sizeof(name)),
	       "whitespace-only custom name must be rejected");
	expect(!beauty_custom_preset_name_normalise("custom", name, sizeof(name)),
	       "reserved custom name must be rejected");
	expect(!beauty_custom_preset_name_normalise("CUSTOM", name, sizeof(name)),
	       "reserved custom name must be case-insensitive");
	expect(!beauty_custom_preset_name_normalise("natural", name, sizeof(name)),
	       "built-in name must be rejected");
	expect(!beauty_custom_preset_name_normalise("NATURAL", name, sizeof(name)),
	       "built-in name must be rejected case-insensitively");
	expect(!beauty_custom_preset_name_normalise("bad\nname", name, sizeof(name)),
	       "control characters must be rejected");

	memset(long_name, 'x', sizeof(long_name));
	long_name[sizeof(long_name) - 1] = '\0';
	expect(!beauty_custom_preset_name_normalise(long_name, name, sizeof(name)),
	       "over-long custom name must be rejected");

	expect(beauty_custom_preset_name_normalise("  My Look  ", name, sizeof(name)),
	       "valid custom name must be accepted");
	expect(strcmp(name, "My Look") == 0, "custom name must be trimmed");

	expect(cinema != NULL, "cinema preset must exist for custom tests");
	if (!cinema)
		return;

	settings = obs_data_create();
	if (!settings)
		return;

	beauty_preset_apply(settings, cinema);
	obs_data_set_bool(settings, S_SKIN_DETECT, false);
	obs_data_set_double(settings, S_AMOUNT, 0.42);
	obs_data_set_double(settings, S_LIGHT_BALANCE, 0.72);
	obs_data_set_double(settings, S_EVEN_TONE, 0.31);
	obs_data_set_double(settings, S_UNDER_EYE, 0.27);
	obs_data_set_double(settings, S_MASK_FEATHER, 0.64);
	obs_data_set_double(settings, S_MASK_CONTRAST, 0.28);
	obs_data_set_double(settings, S_VIBRANCE, 17.0);
	obs_data_set_double(settings, S_TINT, -4.0);
	obs_data_set_double(settings, S_CONTRAST, 9.0);

	expect(!beauty_custom_preset_save("natural", settings),
	       "saving with a built-in name must fail");
	expect(beauty_custom_preset_save("  My Look  ", settings), "valid custom preset must save");
	expect(beauty_custom_preset_count() == 1, "one custom preset must be listed");
	expect(beauty_custom_preset_name_at(0, name, sizeof(name)) && strcmp(name, "My Look") == 0,
	       "custom preset name must round-trip");
	expect(beauty_custom_preset_exists("my look"),
	       "custom preset lookup must be case-insensitive");
	expect(beauty_custom_preset_index_of("my look", &index) && index == 0,
	       "custom preset index must match case-insensitively");
	expect(!beauty_custom_preset_index_of("missing", &index),
	       "missing custom preset must have no index");
	expect(!beauty_custom_preset_index_of("My Look", NULL),
	       "NULL index output must be rejected");
	expect(!beauty_custom_preset_apply(NULL, "My Look"),
	       "custom apply must reject NULL settings");
	expect(!beauty_custom_preset_apply(settings, "missing"),
	       "custom apply must reject unknown names");

	/* Reload from disk to verify persistence rather than the cache. */
	beauty_custom_presets_reload();
	expect(beauty_custom_preset_count() == 1, "custom preset must survive a reload");

	applied = obs_data_create();
	if (applied) {
		beauty_preset_apply(applied, beauty_preset_find("default"));
		obs_data_set_double(applied, S_VIBRANCE, 22.0);
		expect(beauty_custom_preset_apply(applied, "MY LOOK"),
		       "custom preset must apply case-insensitively");
		expect_double(applied, S_AMOUNT, 0.42, "custom apply amount");
		expect_double(applied, S_RADIUS, cinema->radius, "custom apply radius");
		expect_double(applied, S_LIGHT_BALANCE, 0.72, "custom apply light balance");
		expect_double(applied, S_EVEN_TONE, 0.31, "custom apply even tone");
		expect_double(applied, S_UNDER_EYE, 0.27, "custom apply under-eye");
		expect_double(applied, S_MASK_FEATHER, 0.64, "custom apply mask feather");
		expect_double(applied, S_MASK_CONTRAST, 0.28, "custom apply mask contrast");
		expect_double(applied, S_VIBRANCE, 17.0, "custom apply vibrance");
		expect_double(applied, S_TINT, -4.0, "custom apply tint");
		expect_double(applied, S_CONTRAST, 9.0, "custom apply contrast");
		expect(!obs_data_get_bool(applied, S_SKIN_DETECT),
		       "custom preset must restore skin detection");
		obs_data_release(applied);
	}

	/* Saving the same name must overwrite, not duplicate. */
	obs_data_set_double(settings, S_AMOUNT, 0.77);
	expect(beauty_custom_preset_save("my look", settings),
	       "overwriting a custom preset must succeed");
	expect(beauty_custom_preset_count() == 1, "overwrite must not duplicate the preset");

	beauty_custom_presets_reload();
	applied = obs_data_create();
	if (applied) {
		beauty_preset_apply(applied, beauty_preset_find("default"));
		expect(beauty_custom_preset_apply(applied, "My Look"),
		       "overwritten preset must apply");
		expect_double(applied, S_AMOUNT, 0.77, "overwritten amount must persist");
		obs_data_release(applied);
	}

	expect(beauty_custom_preset_delete("MY LOOK"), "custom preset must delete");
	expect(beauty_custom_preset_count() == 0, "custom preset store must be empty again");
	expect(!beauty_custom_preset_delete("My Look"), "deleting a missing preset must fail");

	obs_data_release(settings);
	remove(path);
	remove(backup);
	remove(temp);
	beauty_custom_presets_reload();
}

static void check_legacy_custom_presets(void)
{
	const char *path = "beauty-custom-preset-legacy.json";
	const char *backup = "beauty-custom-preset-legacy.json.bak";
	const char *temp = "beauty-custom-preset-legacy.json.tmp";
	const char *json = "{\n"
			   "  \"version\": 1,\n"
			   "  \"presets\": [\n"
			   "    { \"name\": \"Legacy\", \"amount\": 0.50, "
			   "\"detail\": 0.25 }\n"
			   "  ]\n"
			   "}\n";
	FILE *file;
	obs_data_t *applied;

	remove(path);
	remove(backup);
	remove(temp);
	file = fopen(path, "w");
	expect(file != NULL, "legacy preset file must be writable");
	if (!file)
		return;
	fputs(json, file);
	fclose(file);

	set_custom_path(path);
	beauty_custom_presets_reload();

	applied = obs_data_create();
	if (applied) {
		beauty_preset_apply(applied, beauty_preset_find("default"));
		obs_data_set_double(applied, S_VIBRANCE, 22.0);
		obs_data_set_double(applied, S_TINT, 5.0);
		obs_data_set_double(applied, S_CONTRAST, 30.0);
		expect(beauty_custom_preset_apply(applied, "Legacy"),
		       "version 1 custom preset must still apply");
		expect_double(applied, S_AMOUNT, 0.50, "legacy custom amount");
		expect_double(applied, S_DETAIL, 0.25, "legacy custom detail");
		expect_double(applied, S_RADIUS, 6.0,
			      "legacy custom missing radius must use Default");
		expect_double(applied, S_LIGHT_BALANCE, 0.35,
			      "legacy custom missing light balance must use Default");
		expect_double(applied, S_EVEN_TONE, 0.0,
			      "legacy custom missing even tone must use Default");
		expect_double(applied, S_UNDER_EYE, 0.0,
			      "legacy custom missing under-eye must use Default");
		expect_double(applied, S_VIBRANCE, 0.0,
			      "legacy custom missing vibrance must stay neutral");
		expect_double(applied, S_TINT, 0.0, "legacy custom missing tint must stay neutral");
		expect_double(applied, S_CONTRAST, 0.0,
			      "legacy custom missing contrast must stay neutral");
		obs_data_release(applied);
	}

	remove(path);
	remove(backup);
	remove(temp);
	beauty_custom_presets_reload();
}

static void check_preset_export_import(void)
{
	const char *store = "beauty-preset-io-store.json";
	const char *store_backup = "beauty-preset-io-store.json.bak";
	const char *store2 = "beauty-preset-io-store2.json";
	const char *store2_backup = "beauty-preset-io-store2.json.bak";
	const char *exported = "beauty-preset-io-export.json";
	const char *backup = "beauty-preset-io-export.json.bak";
	const char *temp = "beauty-preset-io-export.json.tmp";
	const char *bad_file = "beauty-preset-io-bad.json";
	const char *bad_backup = "beauty-preset-io-bad.json.bak";
	const char *bulk_file = "beauty-preset-io-bulk.json";
	const char *bulk_backup = "beauty-preset-io-bulk.json.bak";
	obs_data_t *settings;
	size_t skipped = 0;
	FILE *file;

	/* Safe-save leaves a .bak next to the store, and loading falls back to
	 * it when the main file is gone.  Remove both or a previous run leaks
	 * presets into this one. */
	remove(store);
	remove(store_backup);
	remove(store2);
	remove(store2_backup);
	remove(exported);
	remove(backup);
	remove(temp);
	remove(bad_file);
	remove(bad_backup);
	remove(bulk_file);
	remove(bulk_backup);

	set_custom_path(store);
	beauty_custom_presets_reload();

	settings = obs_data_create();
	if (!settings)
		return;

	beauty_preset_apply(settings, beauty_preset_find("cinema"));
	obs_data_set_double(settings, S_AMOUNT, 0.21);
	obs_data_set_double(settings, S_VIBRANCE, 17.0);
	obs_data_set_double(settings, S_TINT, -4.0);
	obs_data_set_double(settings, S_CONTRAST, 9.0);
	expect(beauty_custom_preset_save("Share One", settings),
	       "first preset must save for export");
	obs_data_set_double(settings, S_AMOUNT, 0.78);
	expect(beauty_custom_preset_save("Share Two", settings),
	       "second preset must save for export");

	expect(!beauty_custom_presets_export(NULL), "NULL export path must be rejected");
	expect(!beauty_custom_presets_export(""), "empty export path must be rejected");
	expect(beauty_custom_presets_export(exported), "custom presets must export");

	file = fopen(exported, "r");
	expect(file != NULL, "exported preset file must exist");
	if (file)
		fclose(file);

	/* A fresh store proves the import reads the file, not the cache. */
	set_custom_path(store2);
	beauty_custom_presets_reload();
	expect(beauty_custom_preset_count() == 0, "second store must start empty");
	expect(beauty_custom_presets_import(exported, &skipped, NULL, false) == 2,
	       "both exported presets must import");
	expect(skipped == 0, "valid import must not skip entries");
	expect(beauty_custom_preset_count() == 2, "imported presets must be listed");
	expect(beauty_custom_preset_exists("share one"),
	       "imported preset lookup must be case-insensitive");

	obs_data_set_double(settings, S_AMOUNT, 0.0);
	obs_data_set_double(settings, S_VIBRANCE, 22.0);
	obs_data_set_double(settings, S_TINT, 5.0);
	obs_data_set_double(settings, S_CONTRAST, 30.0);
	expect(beauty_custom_preset_apply(settings, "Share One"), "imported preset must apply");
	expect_double(settings, S_AMOUNT, 0.21, "imported preset amount");
	expect_double(settings, S_VIBRANCE, 17.0, "imported preset vibrance");
	expect_double(settings, S_TINT, -4.0, "imported preset tint");
	expect_double(settings, S_CONTRAST, 9.0, "imported preset contrast");

	/* Importing the same file again replaces, never duplicates. */
	expect(beauty_custom_presets_import(exported, &skipped, NULL, false) == 2,
	       "second import must still report two entries");
	expect(beauty_custom_preset_count() == 2, "second import must not duplicate presets");

	/* Reserved names are skipped, valid neighbours still import. */
	file = fopen(bad_file, "w");
	if (file) {
		fputs("{\"version\":2,\"presets\":["
		      "{\"name\":\"natural\",\"amount\":0.5},"
		      "{\"name\":\"Kept\",\"amount\":0.33}]}",
		      file);
		fclose(file);
		expect(beauty_custom_presets_import(bad_file, &skipped, NULL, false) == 1,
		       "only the valid entry must import");
		expect(skipped == 1, "reserved name must be counted as skipped");
		expect(beauty_custom_preset_exists("Kept"), "valid neighbour must import");
	}

	expect(beauty_custom_presets_import("beauty-preset-io-missing.json", &skipped, NULL,
					    false) == 0,
	       "missing import file must return zero");

	/* One entry beyond BEAUTY_CUSTOM_PRESET_IMPORT_MAX proves the dry-run
	 * reports the same cap the real import applies. */
	file = fopen(bulk_file, "w");
	if (file) {
		fputs("{\"version\":2,\"presets\":[", file);
		for (size_t i = 0; i < BEAUTY_CUSTOM_PRESET_IMPORT_MAX + 1; i++) {
			if (i > 0)
				fputc(',', file);
			fprintf(file, "{\"name\":\"Bulk %zu\",\"amount\":0.4}", i);
		}
		fputs("]}", file);
		fclose(file);
	}

	/* The dry-run must report the same names the import would touch without
	 * changing the store. */
	{
		struct beauty_custom_preset_import_summary summary;

		memset(&summary, 0xaa, sizeof(summary));
		expect(!beauty_custom_presets_inspect(NULL, &summary),
		       "NULL inspect path must be rejected");
		expect(!summary.file_read, "failed inspect must not look readable");

		expect(!beauty_custom_presets_inspect("beauty-preset-io-missing.json", &summary),
		       "missing inspect file must return false");
		expect(!summary.file_read, "missing inspect file must not be readable");

		expect(beauty_custom_presets_inspect(exported, &summary),
		       "exported file must be inspectable");
		expect(summary.file_read, "exported file must report as readable");
		expect(summary.total == 2, "inspect must count both exported entries");
		expect(summary.valid == 2, "inspect must count both entries as valid");
		expect(summary.invalid == 0, "inspect must not invent invalid entries");
		expect(summary.conflicts == 2, "inspect must detect both name conflicts");
		expect(beauty_custom_preset_count() == 3, "inspect must not change the store");

		expect(beauty_custom_presets_inspect(bad_file, &summary),
		       "mixed file must be inspectable");
		expect(summary.total == 2, "mixed file must report both entries");
		expect(summary.valid == 1, "mixed file must report one valid entry");
		expect(summary.invalid == 1, "mixed file must report the reserved name");
		expect(summary.conflicts == 1, "mixed file must report the existing name");

		expect(beauty_custom_presets_inspect(bulk_file, &summary),
		       "over-limit file must be inspectable");
		expect(summary.total == BEAUTY_CUSTOM_PRESET_IMPORT_MAX + 1,
		       "inspect must report the real entry count");
		expect(summary.valid == BEAUTY_CUSTOM_PRESET_IMPORT_MAX,
		       "inspect must cap valid entries at the import limit");
		expect(summary.invalid == 1,
		       "inspect must count the entry past the import limit as invalid");
		expect(summary.conflicts == 0, "bulk names must not conflict with the store");
		expect(beauty_custom_preset_count() == 3,
		       "inspecting an over-limit file must not change the store");
	}

	obs_data_release(settings);
	remove(store);
	remove(store_backup);
	remove(store2);
	remove(store2_backup);
	remove(exported);
	remove(backup);
	remove(temp);
	remove(bad_file);
	remove(bad_backup);
	remove(bulk_file);
	remove(bulk_backup);
	beauty_custom_presets_reload();
}

static void check_preset_management(void)
{
	const char *store = "beauty-preset-manage-store.json";
	const char *store_backup = "beauty-preset-manage-store.json.bak";
	const char *store_temp = "beauty-preset-manage-store.json.tmp";
	const char *replace_file = "beauty-preset-manage-replace.json";
	const char *replace_backup = "beauty-preset-manage-replace.json.bak";
	const char *invalid_file = "beauty-preset-manage-invalid.json";
	const char *invalid_backup = "beauty-preset-manage-invalid.json.bak";
	char name[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];
	obs_data_t *settings;
	obs_data_t *applied;
	size_t skipped = 0;
	size_t index = 99;
	FILE *file;

	remove(store);
	remove(store_backup);
	remove(store_temp);
	remove(replace_file);
	remove(replace_backup);
	remove(invalid_file);
	remove(invalid_backup);

	set_custom_path(store);
	beauty_custom_presets_reload();

	settings = obs_data_create();
	if (!settings)
		return;

	beauty_preset_apply(settings, beauty_preset_find("default"));
	obs_data_set_double(settings, S_AMOUNT, 0.11);
	expect(beauty_custom_preset_save("Beta", settings), "management Beta must save");
	obs_data_set_double(settings, S_AMOUNT, 0.22);
	expect(beauty_custom_preset_save("alpha", settings), "management alpha must save");
	obs_data_set_double(settings, S_AMOUNT, 0.33);
	expect(beauty_custom_preset_save("Zeta", settings), "management Zeta must save");
	expect(beauty_custom_preset_count() == 3, "management store must hold three presets");

	expect(beauty_custom_preset_rename("Beta", "Gamma") == BEAUTY_CUSTOM_PRESET_OK,
	       "rename must succeed");
	expect(beauty_custom_preset_exists("Gamma"), "renamed preset must exist");
	expect(!beauty_custom_preset_exists("Beta"), "old name must be gone after rename");
	expect(beauty_custom_preset_rename("Gamma", "ALPHA") == BEAUTY_CUSTOM_PRESET_NAME_EXISTS,
	       "rename onto an existing name must be rejected");
	expect(beauty_custom_preset_rename("missing", "Anything") == BEAUTY_CUSTOM_PRESET_NOT_FOUND,
	       "renaming a missing preset must report not found");
	expect(beauty_custom_preset_rename("Gamma", " ") == BEAUTY_CUSTOM_PRESET_INVALID_NAME,
	       "renaming to an invalid name must be rejected");
	expect(beauty_custom_preset_rename("Gamma", "gamma") == BEAUTY_CUSTOM_PRESET_OK,
	       "case-only rename must be allowed");
	expect(beauty_custom_preset_index_of("gamma", &index) && index < 3,
	       "renamed preset must still have an index");

	applied = obs_data_create();
	if (applied) {
		beauty_preset_apply(applied, beauty_preset_find("default"));
		expect(beauty_custom_preset_apply(applied, "gamma"), "renamed preset must apply");
		expect_double(applied, S_AMOUNT, 0.11, "rename must preserve values");
		obs_data_release(applied);
	}

	expect(beauty_custom_preset_duplicate("alpha", "Alpha Copy") == BEAUTY_CUSTOM_PRESET_OK,
	       "duplicate must succeed");
	expect(beauty_custom_preset_count() == 4, "duplicate must add one preset");
	expect(beauty_custom_preset_duplicate("alpha", "ALPHA COPY") ==
		       BEAUTY_CUSTOM_PRESET_NAME_EXISTS,
	       "duplicate onto an existing name must be rejected");
	expect(beauty_custom_preset_duplicate("missing", "Copy") == BEAUTY_CUSTOM_PRESET_NOT_FOUND,
	       "duplicating a missing preset must report not found");
	expect(beauty_custom_preset_duplicate("alpha", "") == BEAUTY_CUSTOM_PRESET_INVALID_NAME,
	       "duplicate to an invalid name must be rejected");

	applied = obs_data_create();
	if (applied) {
		beauty_preset_apply(applied, beauty_preset_find("default"));
		expect(beauty_custom_preset_apply(applied, "Alpha Copy"),
		       "duplicated preset must apply");
		expect_double(applied, S_AMOUNT, 0.22, "duplicate must copy values");
		obs_data_release(applied);
	}

	expect(beauty_custom_presets_sort(), "sort must persist");
	expect(beauty_custom_preset_name_at(0, name, sizeof(name)) && strcmp(name, "alpha") == 0,
	       "sort must put alpha first");
	expect(beauty_custom_preset_name_at(1, name, sizeof(name)) &&
		       strcmp(name, "Alpha Copy") == 0,
	       "sort must be case-insensitive");
	expect(beauty_custom_preset_name_at(3, name, sizeof(name)) && strcmp(name, "Zeta") == 0,
	       "sort must put Zeta last");

	file = fopen(replace_file, "w");
	if (file) {
		fputs("{\"version\":2,\"presets\":["
		      "{\"name\":\"Only One\",\"amount\":0.44},"
		      "{\"name\":\"natural\",\"amount\":0.5}]}",
		      file);
		fclose(file);
		expect(beauty_custom_presets_import(replace_file, &skipped, NULL, true) == 1,
		       "replace import must keep only the valid entry");
		expect(skipped == 1, "replace import must count the skipped entry");
		expect(beauty_custom_preset_count() == 1,
		       "replace import must drop the previous presets");
		expect(beauty_custom_preset_exists("Only One"),
		       "replace import must add the new preset");
		expect(!beauty_custom_preset_exists("alpha"),
		       "replace import must remove old presets");
	}

	file = fopen(invalid_file, "w");
	if (file) {
		fputs("{\"version\":2,\"presets\":[{\"name\":\"natural\",\"amount\":0.5}]}", file);
		fclose(file);
		expect(beauty_custom_presets_import(invalid_file, &skipped, NULL, true) == 0,
		       "invalid-only replace import must import nothing");
		expect(beauty_custom_preset_count() == 1,
		       "invalid-only replace import must keep the store");
		expect(beauty_custom_preset_exists("Only One"),
		       "invalid-only replace import must keep existing presets");
	}

	expect(beauty_custom_presets_import("beauty-preset-manage-missing.json", &skipped, NULL,
					    true) == 0,
	       "missing replace import must return zero");
	expect(beauty_custom_preset_count() == 1, "missing replace import must keep the store");

	obs_data_release(settings);
	remove(store);
	remove(store_backup);
	remove(store_temp);
	remove(replace_file);
	remove(replace_backup);
	remove(invalid_file);
	remove(invalid_backup);
	beauty_custom_presets_reload();
}

int main(void)
{
	/* obs_data_* is self-contained; no graphics/display or obs_startup(). */
	check_table();
	check_lookup();
	check_apply();
	check_default_preset();
	check_null_arguments();
	check_custom_presets();
	check_legacy_custom_presets();
	check_preset_export_import();
	check_preset_management();

	if (failures) {
		fprintf(stderr, "%d preset test failure(s)\n", failures);
		return 1;
	}

	printf("OK: built-in and custom presets, lookup, apply, defaults and NULL handling "
	       "verified\n");
	return 0;
}
