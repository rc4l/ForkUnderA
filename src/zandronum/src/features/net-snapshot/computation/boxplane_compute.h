// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: boxplane_compute.h
//
// Description: The floor and ceiling a projectile mirror's box finds along
// its path, read once a record a tic step at a time as the server's missile
// finds them by its box: the steps a path has, the plane a plane clamp holds
// a pose to between a step's ends, and what the reads cost a frame. Pure:
// ghostactor.cpp reads the planes.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_BOXPLANE_COMPUTE_H__
#define __SNAP_BOXPLANE_COMPUTE_H__

#include <stdint.h>

// [Kaori-Chani] A tic step's floor and ceiling under the box in raw fixed units, at its start and
// its end, which differ only on a slope the box's plane lies on.
struct SnapStepPlanes
{
	int64_t			floorFrom, floorTo;
	int64_t			ceilFrom, ceilTo;
};

// [Kaori-Chani] The box's plane reads over a window: in all, its frames, the most a frame made, and
// the frame still counting.
struct SnapPlaneReadCost
{
	unsigned int	reads;
	unsigned int	frames;
	unsigned int	worst;
	unsigned int	now;
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The tic steps of a path `reach` long at `speed` a tic, each starting short of its
// reach, none for a path that doesn't move.
unsigned int ComputePlaneSteps(double speed, double reach);

// [Kaori-Chani] The floor (ceiling true: ceiling) a plane clamp holds a pose `along` its path to:
// the box's at the step it is in, between that step's ends, or the centre's where higher (lower).
int64_t ComputeClampPlane(const SnapStepPlanes * steps, unsigned int count, double speed,
	double along, bool ceiling, int64_t centre);

// [Kaori-Chani] Ends a frame's count of reads, adding it to the window's and keeping the worst.
void ComputePlaneReadFrame(SnapPlaneReadCost & c);

// [Kaori-Chani] Whether a plane's height or a polyobject's place moved from the value kept, which
// it then keeps.
bool ComputeKeptMoved(int64_t & kept, int64_t now);

}} // namespace zx::netsnapshot

#endif // __SNAP_BOXPLANE_COMPUTE_H__
