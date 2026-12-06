// [MGOOOOOO] An actor's hit shape: a regular polygon of 4 to 32 sides with flat sides facing the map axes at its attack radius, so 4 sides is the box every actor had.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
#ifndef ZX_HITSHAPE_COMPUTE_H
#define ZX_HITSHAPE_COMPUTE_H

#include <cstdint>

namespace zx { namespace hitshape {

enum
{
	kHitSidesBox = 4,	// [MGOOOOOO] the axis-aligned box
	kHitSidesMax = 32,
};

// [MGOOOOOO] The side count a requested one gives: the box below 8, otherwise rounded down to a multiple of 4 and at most 32.
int ComputeHitSides(int requested);

// [MGOOOOOO] A face's outward normal as a 16.16 unit vector, face 0 facing +x and the rest following anticlockwise.
struct HitNormal
{
	int32_t x, y;
};
HitNormal ComputeHitNormal(int sides, int face);

// [MGOOOOOO] The corner between a face and the next one anticlockwise, for a polygon whose flat sides are 1 from its centre.
struct HitCorner
{
	double x, y;
};
HitCorner ComputeHitCorner(int sides, int face);

// [MGOOOOOO] How far from its centre the flat sides of the smallest such polygon reaching the offset (dx, dy) are, in the offset's units, with each offset capped at 2^44.
int64_t ComputeHitGauge(int64_t dx, int64_t dy, int sides);

// [MGOOOOOO] The part enter..exit of the line o + t*d inside the polygon whose flat sides are radius from the origin, which misses when the radius is not positive.
struct HitSpan
{
	bool hit;
	double enter, exit;
};
HitSpan ComputeHitRaySpan(double ox, double oy, double dx, double dy, double radius, int sides);

// [MGOOOOOO] Where a trace from o along d meets the polygon: where it enters, 0 when it starts inside, or with crossSection where it passes level with the centre, as Doom's corner-to-corner test counts it.
struct HitMeet
{
	bool hit;
	double frac;
};
HitMeet ComputeHitTraceMeet(double ox, double oy, double dx, double dy, double radius, int sides, bool crossSection);

}} // namespace zx::hitshape

#endif // ZX_HITSHAPE_COMPUTE_H
