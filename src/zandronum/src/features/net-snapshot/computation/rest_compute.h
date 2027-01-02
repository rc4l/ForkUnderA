// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: rest_compute.h
//
// Description: A mirror at rest, which the tic fill passes over: when one may
// rest and for how long, what ends it, the tics it is paid as it wakes, and
// the check that a visit would have changed nothing.
// Pure: ghostactor.cpp keeps the rests and reads the actors.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_REST_COMPUTE_H__
#define __SNAP_REST_COMPUTE_H__

// [Kaori-Chani] The longest a rest lasts in tics, by its id between these two.
#define SNAP_REST_LEAST	33
#define SNAP_REST_MOST	64

namespace zx { namespace netsnapshot {

// [Kaori-Chani] What a tic fill's visit found of a mirror, any of which but the first keeps it up.
struct SnapRestVisit
{
	// [Kaori-Chani] Nothing new and no frame due (ComputeTicIdle).
	bool bIdle;
	// [Kaori-Chani] Its sample, a fade or looks its flags blend may change with time alone.
	bool bMoves;
	// [Kaori-Chani] A target, user words, held tics or the hard resync are still to come.
	bool bOwed;
	// [Kaori-Chani] A player's, or a flight, a hold, a stick or a legacy copy has it.
	bool bDriven;
};
bool ComputeMayRest(const SnapRestVisit& v);

// [Kaori-Chani] The most tics an id rests, so mirrors that fell asleep together don't wake so.
int ComputeRestCap(unsigned int id);

// [Kaori-Chani] The tics past its walk's tic a mirror is next visited, its frame's (below 0 one
// that never ends) or its cap, 0 where that skips no visit.
int ComputeRestTics(int stateTics, int cap);

// [Kaori-Chani] What a tic fill does `since` tics after the walk's tic with a mirror at rest:
// passes over it, visits it for its check (checkAt 0 for none), or wakes it, as a clock put back
// does too.
enum SnapRestStep { SNAP_REST_ON, SNAP_REST_CHECK, SNAP_REST_OVER };
SnapRestStep ComputeRestStep(int since, int restTics, int checkAt);

// [Kaori-Chani] A frame's tics once `slept` of them passed, which end none.
int ComputeRestPaid(int stateTics, int slept);

// [Kaori-Chani] The tic of a rest its check visits it on, any of those it skips, for one rest in
// `share`, `turn` telling an id's rests apart; 0 for none.
int ComputeRestCheckAt(unsigned int id, unsigned int turn, int restTics, int share);

// [Kaori-Chani] The tiers' distances squared, the hysteresis in, and the tier (0 near, 1 mid,
// 2 far) one at `tier` goes to at a distance.
struct SnapTierBands
{
	long long nearIn, nearOut, farIn, farOut;
};
int ComputeViewTier(int tier, long long distSq, const SnapTierBands& bands);

// [Kaori-Chani] Whether the body went half the solid band's distance or more from where solidity
// was last judged, its way squared in map units.
bool ComputeSolidStale(long long movedSq, int dist);

// [Kaori-Chani] Whether a mirror is solid at a distance from the body, one that is keeping it to
// `out`, one that isn't turning so within `in` where its class collides.
bool ComputeMirrorSolid(bool bMay, bool bClass, bool bSolid, long long distSq, long long in,
	long long out);

// [Kaori-Chani] A mirror as the check compares it, and the parts two of them differ in.
struct SnapRestPose
{
	long long		at[3], start[3], vel[3], alpha;
	unsigned int	angle, startAngle, pitch;
	unsigned int	flags, renderflags, effects;
	const void *	state;
	int				sprite, frame, tics, clock;
};
enum
{
	SNAP_REST_PLACE = 1, SNAP_REST_START = 2, SNAP_REST_VEL = 4, SNAP_REST_TURN = 8,
	SNAP_REST_LOOK = 16, SNAP_REST_FLAGS = 32, SNAP_REST_STATE = 64, SNAP_REST_TICS = 128,
	SNAP_REST_CLOCK = 256
};
unsigned int ComputeRestDiffers(const SnapRestPose& a, const SnapRestPose& b);
// [Kaori-Chani] Those parts by name, for the report.
void ComputeRestPartsText(unsigned int parts, char * pOut, unsigned int size);

}} // namespace zx::netsnapshot

#endif // __SNAP_REST_COMPUTE_H__
