// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a blast's hole is made uneven: an outline drawn in here and there, and lumps in it deeper or less deep than the rest, all from one seed so that it comes out the same every time.

#ifndef ZX_DIGROUGH_COMPUTE_H
#define ZX_DIGROUGH_COMPUTE_H

#include <vector>

#include "features/level-geometry/computation/geometry_compute.h"

namespace zx { namespace leveledit {

using levelgeometry::Point;

// [Doruk-Aksoy] How the outline varies, FUA_DIG_ in ACS beside the DigFlags: every other corner drawn in, or neighbours alike.
enum RoughFlag
{
	kRoughSpikes = 1 << 11,
	kRoughSmooth = 1 << 12,
	kRoughFlags = kRoughSpikes | kRoughSmooth,
};

const double kMostJagged = 0.9;
const int kMostLumps = 16;

struct Roughness
{
	double jagged = 0;     // [Doruk-Aksoy] the part of the radius a corner may be drawn in by, up to kMostJagged
	double uneven = 0;     // [Doruk-Aksoy] the part of the depth a lump may differ by, up to 1
	int lumps = 0;
	int seed = 0;
	int flags = 0;
};
bool ComputeRoughnessKnown(const Roughness &rough);

// [Doruk-Aksoy] The `step`th random number of a seed, from 0 up to but not including 1.
double ComputeRandomPart(int seed, int step);

// [Doruk-Aksoy] ComputePolygon with its corners drawn in and moved round a little, each still seen from the centre; that polygon itself when nothing is jagged.
std::vector<Point> ComputeRoughPolygon(const Point &centre, double radius, int corners, double angle, const Roughness &rough);

// [Doruk-Aksoy] Part of a hole's floor, `depth` times as deep as the hole there.
struct Lump
{
	Point centre;
	double radius;
	int corners;
	double angle;
	double depth;
	int seed;
};
std::vector<Lump> ComputeLumps(const Point &centre, double radius, const Roughness &rough);

}} // namespace zx::leveledit

#endif
