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

unsigned int zx::netsnapshot::ComputePlaneSteps(double speed, double reach)
{
	if ((speed <= 0.0) || (reach <= 0.0))
		return 0;
	return (unsigned int)ceil(reach / speed);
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
