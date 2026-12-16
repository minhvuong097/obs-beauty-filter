/*
 * OBS Beauty Filter - properties internals
 *
 * Helpers shared by the properties page and the preset callback unit.
 *
 * Copyright (C) 2026 OBS Beauty Filter contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "beauty-filter-internal.h"

#include <stdio.h>

static inline void beauty_set_status(struct beauty_filter *filter, const char *text)
{
	if (!filter)
		return;

	if (!text) {
		filter->preset_status[0] = '\0';
		return;
	}

	(void)snprintf(filter->preset_status, sizeof(filter->preset_status), "%s", text);
}

static inline struct beauty_filter *properties_filter(obs_properties_t *props, void *data)
{
	struct beauty_filter *filter = obs_properties_get_param(props);

	return filter ? filter : data;
}
