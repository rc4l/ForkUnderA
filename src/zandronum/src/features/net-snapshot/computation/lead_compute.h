// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: lead_compute.h
//
// Description: Where a player is guessed to stand a tic on from their newest record,
// which is where their clients draw them and a server puts them for a shot, and
// two tics on, for a client the next record is late to: by their velocity,
// stopped at walls and floors, from what the wire told alone, so that both
// sides guess the same. Pure: lead.cpp reads the map.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_LEAD_COMPUTE_H__
#define __SNAP_LEAD_COMPUTE_H__

#include "basictypes.h"		// fixed_t, WORD

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The tics in a row a player with speed must stand still for to be guessed on their
// record, as a freeze or a tic with no command of theirs has them.
static const int SNAP_LEAD_STILL = 2;
// [Kaori-Chani] The most steps a guess's way is checked in, a unit each till they are more.
static const int SNAP_LEAD_STEPS = 128;

// [Kaori-Chani] A player's record as the wire rounds it, and the height it is drawn at, a standing
// player's being their floor's, turned over (ComputeStandTurn) for one who hangs, `hang` tall.
struct SnapLeadTold
{
	int		tic;
	fixed_t	at[3];
	fixed_t	z;
	fixed_t	vel[3];
	WORD	misc;
	fixed_t	hang;
};

// [Kaori-Chani] The guess from the record of `tic`: whether it moved them, and whether they stand
// on the floor there, which a box `inset` less in radius finds; and the same two tics on. Heights
// are the record's `z`'s, turned over where `hang` is.
struct SnapLeadPlace
{
	int		tic;
	fixed_t	hang;
	fixed_t	at[3];
	bool	bMoved;
	bool	bStands;
	fixed_t	inset;
	fixed_t	ahead[3];
	bool	bAheadStands;
};

// [Kaori-Chani] A player's last two records' places, and the tics each had stood still for.
struct SnapLeadSeen
{
	int		tic;
	fixed_t	at[3];
	int		still;
};
struct SnapLeadStill
{
	int				count;
	SnapLeadSeen	now, was;
};

void ComputeLeadReset(SnapLeadStill& s);

// [Kaori-Chani] Notes a record, a tic's later part in place of its first, and tells whether the
// player is guessed on it: with no speed, or still for SNAP_LEAD_STILL tics.
bool ComputeLeadRests(SnapLeadStill& s, const SnapLeadTold& told);

// [Kaori-Chani] The guess that leaves a player on their record, and the one that moves them by
// their velocity with nothing in the way.
SnapLeadPlace ComputeLeadStays(const SnapLeadTold& told);
SnapLeadPlace ComputeLeadFree(const SnapLeadTold& told);

// [Kaori-Chani] Whether the player of the record last noted may be guessed a second tic on.
bool ComputeLeadGoesOn(const SnapLeadStill& s, const SnapLeadTold& told);

// [Kaori-Chani] The place two tics on, by `guess(record)` over again from the first; for one dead,
// or whose record hasn't moved, the first itself, so that no late record has them run on.
template <class Guess>
void ComputeLeadAhead(const SnapLeadStill& s, const SnapLeadTold& told, SnapLeadPlace& out,
	Guess guess)
{
	SnapLeadPlace ahead = out;
	if (ComputeLeadGoesOn(s, told))
	{
		SnapLeadTold next = told;
		for (int a = 0; a < 3; ++a)
			next.at[a] = out.at[a];
		next.z = out.at[2];
		ahead = guess(next);
	}
	for (int a = 0; a < 3; ++a)
		out.ahead[a] = ahead.at[a];
	out.bAheadStands = ahead.bStands;
}

// [MGOOOOOO] How much of its next step a body whose newest record is drawn landed at `landsMS` will have gone by `endMS`, if the next record comes as it lands: all of it at most.
double ComputeLeadShare(unsigned int landsMS, unsigned int endMS, int ticRate);

// [Kaori-Chani] A player's height as their record tells it, from what they stand at: crouched by
// its steps, and a quarter of it dead.
fixed_t ComputeLeadHeight(fixed_t full, WORD misc);

// [Kaori-Chani] The halves of a unit that height is off by at most, half of one of a crouch's steps
// and nothing standing full, which moves the top of one who hangs `hang` tall.
double ComputeLeadLoose(fixed_t hang, WORD misc);

// [Kaori-Chani] The steps a way is checked in, and the place along an axis `done` of them on.
int ComputeLeadSteps(const fixed_t vel[3]);
fixed_t ComputeLeadAlong(fixed_t from, fixed_t vel, int done, int steps);

// [Kaori-Chani] Whether a body at `z` goes through an opening, which raises it to a step it takes;
// for a reversed one both are the other way up.
bool ComputeLeadPasses(fixed_t top, fixed_t bottom, fixed_t height, fixed_t maxStep,
	bool bReversed, fixed_t& z);

// [Kaori-Chani] The floor and ceiling at a guess, each the other turned over for one who hangs, the
// body's height, and whether that floor is the slope the record stood on.
struct SnapLeadGround
{
	fixed_t	floorZ, ceilingZ;
	fixed_t	height;
	bool	bSlope;
};

// [Kaori-Chani] Whether a floor `planeZ` high at the record's place, rising `tilt` a unit, is the
// one a record with no vertical speed stood on.
bool ComputeLeadOnSlope(const SnapLeadTold& told, fixed_t planeZ, double tilt);

// [Kaori-Chani] The guess's height from `z`, where the way left it: by the vertical speed or along
// the slope, between the ceiling and the floor.
void ComputeLeadLands(const SnapLeadTold& told, fixed_t z, const SnapLeadGround& ground,
	SnapLeadPlace& out);

// [Kaori-Chani] A guess's way over the map: by the velocity where `open(x, y)` has it, else along
// x or y alone, which slides it along a wall, till neither goes on.
template <class Open>
void ComputeLeadWalk(const SnapLeadTold& told, Open open, fixed_t& x, fixed_t& y)
{
	static const int ways[3][2] = { { 1, 1 }, { 1, 0 }, { 0, 1 } };
	const int steps = ComputeLeadSteps(told.vel);
	int doneX = 0, doneY = 0;
	bool bGoes = true;
	x = told.at[0];
	y = told.at[1];
	for (int k = 0; bGoes && (k < steps); ++k)
	{
		bGoes = false;
		for (int w = 0; (bGoes == false) && (w < 3); ++w)
		{
			const fixed_t nx = ComputeLeadAlong(told.at[0], told.vel[0], doneX + ways[w][0], steps);
			const fixed_t ny = ComputeLeadAlong(told.at[1], told.vel[1], doneY + ways[w][1], steps);
			if (((nx == x) && (ny == y)) || (open(nx, ny) == false))
				continue;
			x = nx;
			y = ny;
			doneX += ways[w][0];
			doneY += ways[w][1];
			bGoes = true;
		}
	}
}

} } // namespace zx::netsnapshot

#endif // __SNAP_LEAD_COMPUTE_H__
