// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: boxplane_compute.cpp
//
// Description: The box planes' pure helpers (see boxplane_compute.h).
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/boxplane_compute.h"

#include <math.h>

#include <algorithm>

unsigned int zx::netsnapshot::ComputePlaneSteps(double speed, double reach)
{
	if ((speed <= 0.0) || (reach <= 0.0))
		return 0;
	return (unsigned int)ceil(reach / speed);
}

bool zx::netsnapshot::ComputeLineStopsStep(double lineStop, double speed, unsigned int k)
{
	return (lineStop >= 0.0) && (lineStop <= (double)k * speed + 1.0);
}

int64_t zx::netsnapshot::ComputeClampPlane(const SnapStepPlanes * steps, unsigned int count,
	double speed, double along, bool ceiling, int64_t centre)
{
	if ((count == 0) || (speed <= 0.0))
		return centre;
	const double t = (along > 0.0) ? along / speed : 0.0;
	unsigned int k = (unsigned int)ceil(t);
	if (k < 1)
		k = 1;
	if (k > count)
		k = count;
	double frac = t - (double)(k - 1);
	if (frac > 1.0)
		frac = 1.0;
	const SnapStepPlanes & s = steps[k - 1];
	const int64_t from = ceiling ? s.ceilFrom : s.floorFrom;
	const int64_t to = ceiling ? s.ceilTo : s.floorTo;
	const int64_t box = from + (int64_t)((double)(to - from) * frac);
	if (ceiling)
		return (box < centre) ? box : centre;
	return (box > centre) ? box : centre;
}

void zx::netsnapshot::ComputePlaneReadFrame(SnapPlaneReadCost & c)
{
	c.reads += c.now;
	++c.frames;
	if (c.now > c.worst)
		c.worst = c.now;
	c.now = 0;
}

bool zx::netsnapshot::ComputeKeptMoved(int64_t & kept, int64_t now)
{
	const bool bMoved = (kept != now);
	kept = now;
	return bMoved;
}

// [Kaori-Chani] Whether a box holds no point, its left past its right or its bottom past its top.
static bool boxplane_Empty(const int64_t box[4])
{
	return (box[0] > box[2]) || (box[1] > box[3]);
}

// [Kaori-Chani] Whether two boxes share a point, their edges included.
static bool boxplane_Meet(const int64_t a[4], const int64_t b[4])
{
	return (a[0] <= b[2]) && (b[0] <= a[2]) && (a[1] <= b[3]) && (b[1] <= a[3]);
}

// [Kaori-Chani] A box's area, in raw units squared.
static double boxplane_Area(const int64_t box[4])
{
	return ((double)box[2] - (double)box[0]) * ((double)box[3] - (double)box[1]);
}

void zx::netsnapshot::ComputeMovedBoxAdd(SnapMovedBoxes & moved, const int64_t box[4])
{
	if (moved.bWhole || boxplane_Empty(box))
		return;
	if (moved.count < SNAP_MOVED_BOXES)
	{
		for (int i = 0; i < 4; ++i)
			moved.box[moved.count][i] = box[i];
		++moved.count;
		return;
	}
	unsigned int best = 0;
	double bestGrow = 0.0;
	for (unsigned int k = 0; k < SNAP_MOVED_BOXES; ++k)
	{
		const int64_t * const kept = moved.box[k];
		const int64_t joined[4] = { std::min(kept[0], box[0]), std::min(kept[1], box[1]),
			std::max(kept[2], box[2]), std::max(kept[3], box[3]) };
		const double grow = boxplane_Area(joined) - boxplane_Area(kept);
		if ((k == 0) || (grow < bestGrow))
		{
			best = k;
			bestGrow = grow;
		}
	}
	int64_t * const into = moved.box[best];
	into[0] = std::min(into[0], box[0]);
	into[1] = std::min(into[1], box[1]);
	into[2] = std::max(into[2], box[2]);
	into[3] = std::max(into[3], box[3]);
}

bool zx::netsnapshot::ComputeMovesMeet(const SnapMovedBoxes * gens, unsigned int from,
	unsigned int to, const int64_t box[4])
{
	const unsigned int span = to - from;
	if ((span == 0) || boxplane_Empty(box))
		return false;
	if (span > SNAP_MOVED_GENS)
		return true;
	for (unsigned int n = 1; n <= span; ++n)
	{
		const SnapMovedBoxes & g = gens[(from + n) % SNAP_MOVED_GENS];
		if (g.bWhole)
			return true;
		for (unsigned int k = 0; k < g.count; ++k)
		{
			if (boxplane_Meet(g.box[k], box))
				return true;
		}
	}
	return false;
}
