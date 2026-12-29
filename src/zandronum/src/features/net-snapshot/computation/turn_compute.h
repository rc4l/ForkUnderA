// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: turn_compute.h
//
// Description: A homing missile carried along its turn past its newest record:
// how fast its heading turns, by the records told, and the short straight legs
// its curve is drawn in and swept for walls, planes and actors by. Pure.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_TURN_COMPUTE_H__
#define __SNAP_TURN_COMPUTE_H__

#include "basictypes.h"		// SWORD, BYTE, fixed_t
#include "tables.h"			// angle_t
#include "features/net-snapshot/computation/wall_compute.h"

// [Kaori-Chani] The tics a turn's rate is taken over, two of A_Tracer's, which turns one tic in
// four, and the most turns told in them.
#define SNAP_TURN_TICS	8

// [Kaori-Chani] A heading's turns as records told them, each in radians, left positive, by the
// game tic of the record that told it.
struct SnapTurnLog
{
	int		tic[SNAP_TURN_TICS];
	float	by[SNAP_TURN_TICS];
	BYTE	head, count;		// the newest one's index, and how many are kept
	SWORD	vx, vy;				// the velocity last told, on the wire's scale
	bool	bTold;
};

// [Kaori-Chani] One straight leg of a path: a path of its own, how far along the whole it begins,
// and the tics of the whole it runs from and to.
struct SnapPathLeg
{
	SnapWallPath	path;
	double			from;
	int				fromTic, toTic;
};

// [Kaori-Chani] A path's legs in turn: the whole, its turn, and where the next one begins.
struct SnapLegWalk
{
	SnapWallPath	whole;
	double			turn;
	int				next;
	double			x, y;
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Takes the velocity a record of `gameTic` told; one over 45 degrees off the last is
// a bounce or a new target's, which starts the log over.
void ComputeTurnTake(SnapTurnLog& log, SWORD vx, SWORD vy, int gameTic);

// [Kaori-Chani] The radians a heading turns a tic, by the SNAP_TURN_TICS up to nowTic: 0 for fewer
// than two turns one way in them, as a missile that grazed a wall turned once.
double ComputeTurnRate(const SnapTurnLog& log, int nowTic);

// [Kaori-Chani] The tics leg `j` of a curve runs from and to, 1, 1, 2 and then 4 of them.
void ComputeTurnLeg(int j, int& from, int& to);

// [Kaori-Chani] How far a mover at (vx, vy) that turns by `turn` a tic has gone after `tics`, along
// its legs, each on the mean of its tics' headings, the first's as told; a turn of 0 goes straight.
void ComputeTurnedBy(double vx, double vy, double turn, double tics, double& x, double& y);

// [Kaori-Chani] A path's walk leg by leg, and its next leg, false past its reach. A path that
// doesn't turn is its own and only leg.
SnapLegWalk ComputeLegsOf(const SnapWallPath& p, double turn);
bool ComputeNextLeg(SnapLegWalk& w, SnapPathLeg& leg);

// [Kaori-Chani] A leg begun `from` further back on its own line, so places on it are counted along
// the whole path, as an actor's walk counts them.
SnapWallPath ComputeLegBack(const SnapPathLeg& leg);

// [Kaori-Chani] Whether a path starts inside the box of an actor at (tx, ty), which it passes.
bool ComputeStartsInside(const SnapWallPath& p, double tx, double ty, double hitRadius);

// [Kaori-Chani] How far along a path that turns the place on it nearest to (x, y) lies.
double ComputeTurnedAlong(const SnapWallPath& p, double turn, double x, double y);

// [Kaori-Chani] How much an angle has turned after `tics`.
angle_t ComputeTurnedAngle(double turn, double tics);

// [Kaori-Chani] ComputeStopClamp for a place `along` a curve that turns by `turn` a tic.
bool ComputeTurnedClamp(float stop, const fixed_t origin[3], const fixed_t vel[3], double turn,
	double along, fixed_t at[3]);

}} // namespace zx::netsnapshot

#endif // __SNAP_TURN_COMPUTE_H__
