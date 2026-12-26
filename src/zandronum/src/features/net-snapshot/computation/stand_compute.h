// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: stand_compute.h
//
// Description: Whether a player's record, its height rounded to a whole unit,
// has them standing on this client's own floor, and the height to draw them at
// then: that floor's, carried by it between records as it moves. Pure:
// ghostactor.cpp reads the floors, and capture.cpp the server's own height.
// A player hung by reversed gravity goes through it turned over, their ceiling
// a floor and their top its feet (ComputeStandTurn).
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_STAND_COMPUTE_H__
#define __SNAP_STAND_COMPUTE_H__

#include "basictypes.h"		// fixed_t

namespace zx { namespace netsnapshot {

// [Kaori-Chani] How many tics a moving floor may be ahead of the record it is held against, as a
// client's movers run on, and how many behind, as a late first record leaves them.
static const int SNAP_STAND_BACK = 4;
static const int SNAP_STAND_AHEAD = 2;

// [Kaori-Chani] One player's ground: the floor last read under their record and how far it rose in
// each tic, the newest first, and what the record made of it.
struct SnapStand
{
	bool			bHave;
	fixed_t			hang;					// the record's height for one who hangs, else 0
	int				tic;					// the client's, the floor read at
	fixed_t			at[3];					// the record's place, its height as the wire rounds it
	fixed_t			inset;					// what the box was less in radius
	fixed_t			floorZ;
	fixed_t			rise[SNAP_STAND_BACK];
	int				serverTic;				// the record's
	unsigned int	level;					// records in a row with no vertical speed
	bool			bStands;
	fixed_t			z;						// the height to draw at
};

void ComputeStandReset(SnapStand& s);

// [Kaori-Chani] A place's height as the one who hangs there, `hang` tall, has it from their ground,
// the world turned over so that their ceiling is a floor; itself for 0, and back by the same call.
fixed_t ComputeStandTurn(fixed_t z, fixed_t hang);

// [Kaori-Chani] The floor read again at a later tic: what a stander is carried up by, 0 for no
// stander and for a drop too fast to keep hold of one (PIT_FloorDrop).
fixed_t ComputeStandCarry(SnapStand& s, int tic, fixed_t floorZ);

// [Kaori-Chani] Whether this record is the one the ground was last read for.
bool ComputeStandKnown(const SnapStand& s, const fixed_t at[3], int serverTic);

// [Kaori-Chani] Whether a record stands on a floor, or where that was or will be some tics off once
// level for two: within its rounding, and `loose` halves of a unit more, as on a slope.
bool ComputeStandsOn(const SnapStand& s, fixed_t z, fixed_t floorZ, double loose);

// [Kaori-Chani] Whether a record on that floor stands on a thing's top above it instead.
bool ComputeStandsOnTop(const SnapStand& s, fixed_t z, fixed_t floorZ, fixed_t top);

// [Kaori-Chani] Counts a record as level or not, ahead of ComputeStandsOn.
void ComputeStandLevel(SnapStand& s, bool bLevel);

// [Kaori-Chani] Takes a record: a stander's height is the floor's, and one who no longer stands
// keeps the last until its record's height changes, so stepping off a ledge doesn't pop, but not on
// a thing's top, nor level and further off it than the rounding.
fixed_t ComputeStandTake(SnapStand& s, const fixed_t at[3], int serverTic, int tic, bool bStands,
	bool bOnThing, fixed_t floorZ, fixed_t inset);

// [Kaori-Chani] How far below its place at the tic's end a stander is, `frac` into the tic, on a
// floor drawn between its two heights.
fixed_t ComputeStandLag(const SnapStand& s, fixed_t frac);

// [Kaori-Chani] The height a server rewinds a player to: a stander's own, as its clients draw it,
// and any other's as the wire rounds it, as is one whose clients can't tell they stand by `loose`.
fixed_t ComputeStandPast(fixed_t z, fixed_t floorZ, bool bLevel, bool bOnThing, fixed_t wireZ,
	double loose);

} } // namespace zx::netsnapshot

#endif // __SNAP_STAND_COMPUTE_H__
