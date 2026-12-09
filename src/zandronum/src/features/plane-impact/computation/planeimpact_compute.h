// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Pure rules for where a missile that struck a floor or ceiling during a step first touched it (see ../README.md).
#ifndef ZX_PLANEIMPACT_COMPUTE_H
#define ZX_PLANEIMPACT_COMPUTE_H

#include <cstdint>

namespace zx { namespace planeimpact {

// [MGOOOOOO] How far a box at z, this tall, is clear of a floor (ceiling false) or a ceiling at planeZ, below 0 once it is past the plane.
int64_t ComputePlaneGap(bool ceiling, int64_t z, int64_t height, int64_t planeZ);

// [MGOOOOOO] The part of a step to take back: crossed when the step carried the box from clear of the plane onto or past it.
struct ContactBack
{
	bool crossed;
	int64_t x, y;
};

// [MGOOOOOO] How much of a step (stepX, stepY) to take back to where a box, clear of a plane by gapFrom before the step and by gapTo after it, first touched the plane.
ContactBack ComputeContactBack(int64_t stepX, int64_t stepY, int64_t gapFrom, int64_t gapTo);

// [MGOOOOOO] Whether a box at z, this tall, between a floor and a ceiling at these heights, rests against the plane it struck and fits under or over the other.
bool ComputeRestsOnStruckPlane(bool ceiling, int64_t floorZ, int64_t ceilingZ, int64_t z, int64_t height);

// [MGOOOOOO] Whether a missile's flight ends on a plane it struck, as it neither bounces off it, hugs it nor slides along it.
bool ComputeEndsOnPlane(bool bounces, bool hugs, bool slides);

}} // namespace zx::planeimpact

#endif // ZX_PLANEIMPACT_COMPUTE_H
