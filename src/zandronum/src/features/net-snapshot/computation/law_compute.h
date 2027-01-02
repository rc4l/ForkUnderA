// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: law_compute.h
//
// Description: The server's motion laws over plain values: the gravity law's
// acceleration, and the per-tic step of an entity's straight and gravity
// runs, which set the ballistic bits (design doc 5.2). Pure:
// capture.cpp reads the actor and the level, keeps the runs per id, and
// counts by what these return.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_LAW_COMPUTE_H__
#define __SNAP_LAW_COMPUTE_H__

#include "basictypes.h"		// fixed_t, WORD, BYTE, FRACUNIT

//*****************************************************************************
//	GRAVITY

namespace zx { namespace netsnapshot {

// The gravity law's acceleration in fixed units per tic per tic, GetGravity's
// arithmetic over the level's, sector's and class's gravity, truncated alike.
double ComputeGravityAccel(float levelGravity, float sectorGravity, fixed_t classGravity);

}} // namespace zx::netsnapshot

//*****************************************************************************
//	STRAIGHT AND GRAVITY RUNS

// Heading tolerance, about 1 degree, which a real turn passes and quantization
// and floor friction do not.
#define SNAP_STRAIGHT_TOL	180

// How much velz may change a tic and still hold a heading: at most 6 units over
// SNAP_BALLISTIC_MAX_TICS, where a quarter unit would pass weak gravity.
#define SNAP_STRAIGHT_ZTOL	(FRACUNIT / 16)
// [MGOOOOOO] How far a body's own step may leave its velocity in a tic, under a weave's least but at its turns.
#define SNAP_STRAIGHT_STEP	(FRACUNIT / 8)
// [MGOOOOOO] How much its plan velocity may change a tic, 1.5 units off over SNAP_BALLISTIC_MAX_TICS, where a missile that speeds up went 16 before it was sent.
#define SNAP_STRAIGHT_VTOL	(FRACUNIT / 64)
// The gravity test's second difference, exactly 0 on the server.
#define SNAP_GRAV_ZTOL		(FRACUNIT / 4)

// Tics on one heading before an entity is trusted, below the four or more of a
// missile's run and above the one or two of anything turning.
#define SNAP_STRAIGHT_MIN	3

// One id's runs as the previous tic left them.
struct SnapRunTrack
{
	WORD		lastDir = 0xFFFF;	// BAM >> 16, or 0xFFFF for 'was not moving'
	BYTE		straightRun = 0;	// consecutive tics on the same heading
	BYTE		gravRun = 0;		// consecutive tics of constant acceleration
	fixed_t		lastVelX = 0;		// [MGOOOOOO] the plan velocity at the previous tic
	fixed_t		lastVelY = 0;
	fixed_t		lastVelZ = 0;		// velz at the previous tic
	fixed_t		lastDVelZ = 0;		// velz's change at the previous tic
};

// What one tic's step found.
struct SnapRunStep
{
	bool		bMoving;		// moving in plan this tic
	bool		bCompared;		// moving, with a previous heading to compare against
	bool		bHeld;			// compared, and the heading and velz held
	int			endedBucket;	// the run a turn ended, 1, 2-3, 4-7, 8-15, 16+ tics; -1 if none
};

namespace zx { namespace netsnapshot {

// [MGOOOOOO] Whether a body's own step this tic left the way its velocity goes, between the last tic's and this one's, as A_Weave takes it; never for the first moving tic nor one it stood through (a frozen level).
bool ComputeStepOffCourse(const SnapRunTrack& track, fixed_t velx, fixed_t vely, fixed_t velz,
	fixed_t stepx, fixed_t stepy, fixed_t stepz);

// Advances one id's runs by this tic's velocity (capture.md): still in plan
// they clear, and a turn records the run it ended and starts one of a tic.
// [MGOOOOOO] bOffCourse (ComputeStepOffCourse) ends both runs, whose extrapolation the step has left.
SnapRunStep ComputeRunStep(SnapRunTrack& track, fixed_t velx, fixed_t vely, fixed_t velz,
	bool bOffCourse = false);

}} // namespace zx::netsnapshot

#endif // __SNAP_LAW_COMPUTE_H__
