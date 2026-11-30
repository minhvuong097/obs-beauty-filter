/*
 * libFuzzer harness for the custom-preset name normaliser.
 *
 * The normaliser is the only user-controlled string parser that feeds the
 * preset dropdown, so it must reject control characters, reserved ids and
 * over-long names without reading past the buffer.
 *
 * Build with -DBEAUTY_BUILD_FUZZERS=ON (Clang only); CI runs this for a fixed
 * number of iterations on every push.
 */

#include "beauty-custom-presets.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	if (size > 4096)
		return 0;

	char *input = malloc(size + 1);
	if (!input)
		return 0;

	memcpy(input, data, size);
	input[size] = '\0';

	char out[BEAUTY_CUSTOM_PRESET_MAX_NAME + 1];

	if (beauty_custom_preset_name_normalise(input, out, sizeof(out))) {
		const size_t length = strlen(out);

		/* A successful normalisation must produce a non-empty name that
		 * fits the documented limit and is NUL-terminated. */
		if (length == 0 || length > BEAUTY_CUSTOM_PRESET_MAX_NAME)
			abort();
	}

	free(input);
	return 0;
}
