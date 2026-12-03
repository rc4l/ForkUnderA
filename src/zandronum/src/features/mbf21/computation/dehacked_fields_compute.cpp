// [rc4l] Implementation of the MBF21 DeHackEd field conversions. See dehacked_fields_compute.h.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "dehacked_fields_compute.h"

namespace zx { namespace mbf21 {

namespace { const int64_t FRACUNIT = 65536; }

int ComputeDehGroupStored(int dehValue, bool projectile)
{
	if (dehValue >= 0)
		return dehValue;
	return projectile ? PG_GROUPLESS : 0;
}

int64_t ComputeMeleeRangeFixed(int64_t dehFixedValue)
{
	return dehFixedValue - 20 * FRACUNIT;
}

bool ComputeDsdHackedEnabled(int doomVersion, int patchFormat)
{
	return patchFormat == 6 || doomVersion == 2021;
}

}} // namespace zx::mbf21
