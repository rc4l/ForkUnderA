// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/slope-walk/computation/slopewalk_compute.h"

#include <cmath>

namespace zx { namespace slopewalk {

bool ComputeDriftedOff(int64_t gap, int64_t velx, int64_t vely, int64_t velz, int64_t a, int64_t b, int64_t c)
{
	if (gap <= 0 || velz > 0 || c == 0 || (a == 0 && b == 0))
		return false;
	// [Doruk-Aksoy] A move drops at most the plane's steepness times its length, whichever way it goes.
	const double steepness = std::hypot((double)a, (double)b) / std::fabs((double)c);
	return (double)(gap - kDropSlack) <= steepness * std::hypot((double)velx, (double)vely);
}

}} // namespace zx::slopewalk
