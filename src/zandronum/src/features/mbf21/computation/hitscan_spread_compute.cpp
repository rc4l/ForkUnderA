// [rc4l] Implementation of the MBF21 hitscan-spread math. See hitscan_spread_compute.h.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "hitscan_spread_compute.h"

namespace zx { namespace mbf21 {

int ComputeHitscanAngleBAM(int64_t spreadBam, int rnd1, int rnd2)
{
	return (int)((spreadBam * (rnd1 - rnd2)) / 255);
}

}} // namespace zx::mbf21
