// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How far a wall that moved pushes what stands in its way, and how that pushes what is behind it.

#ifndef ZX_WALLPUSH_COMPUTE_H
#define ZX_WALLPUSH_COMPUTE_H

#include <vector>

#include "features/level-geometry/computation/geometry_compute.h"

namespace zx { namespace leveledit {

using levelgeometry::Point;
using levelgeometry::Segment;

// [Doruk-Aksoy] The room a push leaves between the two, in map units, so neither counts as touching the other after rounding.
const double kPushGap = 1.0 / 64;

// [Doruk-Aksoy] How many bodies in a row one push moves.
const int kPushRow = 32;

struct MovedWall
{
	Segment was, now;
};

// [Doruk-Aksoy] An actor's square, `radius` being half its side.
struct Body
{
	Point at;
	double radius;
};

// [Doruk-Aksoy] The shortest way back to the side of a wall that a body was on before it moved, no way at all when the wall doesn't reach it.
Point ComputeWayOut(const Body &body, const MovedWall &wall);

// [Doruk-Aksoy] Where a body is clear of every one of the walls, or as clear as walls that meet too sharply leave it.
Point ComputeClearOf(const Body &body, const std::vector<MovedWall> &walls);

// [Doruk-Aksoy] Where a body goes that another, which came by `way`, now stands in: on along that when it was ahead, or out past its nearest edge.
Point ComputePushedOn(const Body &mover, const Body &other, const Point &way);

// [Doruk-Aksoy] What the engine knows of the bodies, by any number it likes.
class PushWorld
{
public:
	virtual ~PushWorld() {}
	virtual Body At(int body) const = 0;
	virtual bool Fits(int body, const Point &at) const = 0;                 // [Doruk-Aksoy] between the walls and off anything that can't be pushed
	virtual std::vector<int> InWay(int body, const Point &at) const = 0;    // [Doruk-Aksoy] others that can be pushed and would overlap it there
	virtual void Put(int body, const Point &at) = 0;
};

// [Doruk-Aksoy] Moves a body, with those in its way ahead of it; false, leaving it where it is, when one of them has nowhere to go.
bool ComputePush(PushWorld &world, int body, const Point &to);

}} // namespace zx::leveledit

#endif
