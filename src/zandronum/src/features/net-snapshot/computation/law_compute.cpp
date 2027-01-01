// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: law_compute.cpp
//
// Description: The server's motion laws. See law_compute.h.
//
//-----------------------------------------------------------------------------

#include <math.h>

#include "features/net-snapshot/computation/law_compute.h"

using namespace zx::netsnapshot;

double zx::netsnapshot::ComputeGravityAccel(float levelGravity, float sectorGravity, fixed_t classGravity)
{
	return (double)fixed_t(levelGravity * sectorGravity * ((float)classGravity / float(65536)) * 81.92);
}

// [MGOOOOOO] Whether one axis' step lies between two velocities, SNAP_STRAIGHT_STEP either side: P_ZMovement steps by the one before gravity or after it.
static bool law_StepWithin(fixed_t step, fixed_t before, fixed_t now)
{
	const fixed_t lo = (before < now) ? before : now, hi = (before < now) ? now : before;
	return (step >= lo - SNAP_STRAIGHT_STEP) && (step <= hi + SNAP_STRAIGHT_STEP);
}

// [MGOOOOOO] Whether one axis of the plan velocity stayed within SNAP_STRAIGHT_VTOL over the tic.
static bool law_SpeedHeld(fixed_t now, fixed_t before)
{
	return (now - before <= SNAP_STRAIGHT_VTOL) && (before - now <= SNAP_STRAIGHT_VTOL);
}

bool zx::netsnapshot::ComputeStepOffCourse(const SnapRunTrack& track, fixed_t velx, fixed_t vely, fixed_t velz,
	fixed_t stepx, fixed_t stepy, fixed_t stepz)
{
	if ((track.lastDir == 0xFFFF) || ((stepx == 0) && (stepy == 0) && (stepz == 0)))
		return false;
	return (law_StepWithin(stepx, track.lastVelX, velx) == false) || (law_StepWithin(stepy, track.lastVelY, vely) == false)
		|| (law_StepWithin(stepz, track.lastVelZ, velz) == false);
}

SnapRunStep zx::netsnapshot::ComputeRunStep(SnapRunTrack& track, fixed_t velx, fixed_t vely, fixed_t velz,
	bool bOffCourse)
{
	SnapRunStep step;
	step.bMoving = false;
	step.bCompared = false;
	step.bHeld = false;
	step.endedBucket = -1;

	// Walkers move via P_TryMove and report zero velocity, so they drop out
	// here rather than polluting the histogram with a heading of nothing.
	const double vx = (double)velx, vy = (double)vely;
	if ((vx == 0.0) && (vy == 0.0))
	{
		track.lastDir = 0xFFFF;
		track.lastVelX = track.lastVelY = 0;
		track.lastVelZ = velz;
		track.lastDVelZ = 0;
		track.gravRun = 0;
		track.straightRun = 0;
		return step;
	}
	step.bMoving = true;

	const double ang = atan2(vy, vx);	// -pi..pi
	const WORD dir = (WORD)(((ang + 3.14159265358979) / 6.28318530717959) * 65535.0);
	const WORD prev = track.lastDir;

	if (prev == 0xFFFF)
		track.straightRun = 1;		// first moving tic: no history, run of one
	else
	{
		int d = (int)dir - (int)prev;
		if (d > 32767) d -= 65536;
		else if (d < -32767) d += 65536;
		if (d < 0) d = -d;
		// velz is folded into bHeld, so a run straight in plan but wrong in
		// Z counts as the mispredict it is.
		const int dvz = (int)velz - (int)track.lastVelZ;
		int dz = dvz;
		if (dz < 0) dz = -dz;
		// [MGOOOOOO] The plan speed too, which a heading says nothing of.
		const bool bSteady = law_SpeedHeld(velx, track.lastVelX) && law_SpeedHeld(vely, track.lastVelY);
		const bool bHeld = (bOffCourse == false) && bSteady && (d <= SNAP_STRAIGHT_TOL) && (dz <= SNAP_STRAIGHT_ZTOL);
		step.bCompared = true;
		step.bHeld = bHeld;

		// Constant acceleration: the plan heading holds while velz changes
		// by the same amount each tic.
		{
			int d2z = dvz - (int)track.lastDVelZ;
			if (d2z < 0) d2z = -d2z;
			if ((bOffCourse == false) && (d <= SNAP_STRAIGHT_TOL) && (d2z <= SNAP_GRAV_ZTOL))
			{
				if (track.gravRun < 255)
					++track.gravRun;
			}
			else
				track.gravRun = 1;
		}
		// Stored after the test reads it: stored before, the second difference
		// would always be zero.
		track.lastDVelZ = (fixed_t)dvz;

		if (bHeld)
		{
			if (track.straightRun < 255)
				++track.straightRun;
		}
		else
		{
			// Record the run that just ENDED, then start a new one, so each run
			// is counted once at its true length.
			const int run = track.straightRun;
			step.endedBucket = (run <= 1) ? 0 : (run <= 3) ? 1 : (run <= 7) ? 2
				: (run <= 15) ? 3 : 4;
			track.straightRun = 1;
		}
	}
	track.lastDir = dir;
	track.lastVelX = velx;
	track.lastVelY = vely;
	track.lastVelZ = velz;
	return step;
}
