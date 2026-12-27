// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/surfaces/computation/polywallhost_compute.h"

#include <math.h>

namespace zx { namespace surfaces {

void ComputePolyWallProbe(float ax, float ay, float bx, float by, float &px, float &py)
{
	const float dx = bx - ax, dy = by - ay;
	const float len = sqrtf(dx * dx + dy * dy);
	px = (ax + bx) * 0.5f;
	py = (ay + by) * 0.5f;
	if (len <= 0.f) return;
	// [Doruk-Aksoy] A side's front is on the right of its direction, so its back, the polyobject's inside, is on the left.
	px += -dy / len * kPolyWallProbeInset;
	py += dx / len * kPolyWallProbeInset;
}

bool ComputePegsToOwnSectors(bool polyobject, bool twoSided)
{
	return polyobject && twoSided;
}

}} // namespace zx::surfaces
