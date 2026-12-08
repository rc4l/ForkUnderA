// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/plane-impact/computation/planeimpact_compute.h"
#include "features/fixed64/computation/wide128_compute.h"

namespace zx { namespace planeimpact {

int64_t ComputePlaneGap(bool ceiling, int64_t z, int64_t height, int64_t planeZ)
{
	return ceiling ? planeZ - (z + height) : z - planeZ;
}

ContactBack ComputeContactBack(int64_t stepX, int64_t stepY, int64_t gapFrom, int64_t gapTo)
{
	ContactBack back = { false, 0, 0 };
	if (gapFrom < 0 || gapTo > 0 || gapFrom == gapTo)
		return back;
	// [MGOOOOOO] The box closed on the plane by gapFrom - gapTo over the step, the last -gapTo of it past the plane, so that share of the step comes back.
	back.crossed = true;
	back.x = ComputeMulDivS64(stepX, -gapTo, gapFrom - gapTo);
	back.y = ComputeMulDivS64(stepY, -gapTo, gapFrom - gapTo);
	return back;
}

bool ComputeRestsOnStruckPlane(bool ceiling, int64_t floorZ, int64_t ceilingZ, int64_t z, int64_t height)
{
	return ceiling ? (ceilingZ == z + height && floorZ <= z) : (floorZ == z && ceilingZ >= z + height);
}

bool ComputeEndsOnPlane(bool bounces, bool hugs, bool slides)
{
	return !bounces && !hugs && !slides;
}

}} // namespace zx::planeimpact
