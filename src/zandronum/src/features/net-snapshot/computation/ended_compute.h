// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: The decisions about an actor's end, a record that says its server destroyed it:
// whether a mirror runs its Death now, and from when it is hidden. Pure: ghostactor.cpp asks it.
//

#ifndef __SNAP_ENDED_COMPUTE_H__
#define __SNAP_ENDED_COMPUTE_H__

#include <stddef.h>		// NULL

// [Doruk-Aksoy] The most states of a Death's first tic that are kept and told, as a mod's explosion of many effects takes over 80.
#define SNAP_DEATH_WALK	256

namespace zx { namespace netsnapshot {

// [Kaori-Chani] Whether a mirror runs its actor's last chain on this visit: not while it is still
// drawn on its way from the muzzle, and once for an occupant, by its generation, however late.
bool ComputeEndRuns(bool bArrives, bool bRanOne, unsigned int ranGen, unsigned int gen);

// [Kaori-Chani] Whether a mirror at its actor's end is hidden: once it is off its way from the
// muzzle and the render time has reached the place its actor ended at.
bool ComputeEndHides(bool bArrives, unsigned int posAheadMS);

// [Kaori-Chani] Whether a server keeps a last record of an actor it destroys: where a flight no
// capture carried would go untold, or a Death begun this tic and over, that its mirrors would run.
bool ComputeEndKept(bool bCarried, bool bFlown, bool bDiedNow, bool bRuns);

// [Kaori-Chani] The captures a kept record goes on in once every client has it, for the flight to
// be drawn to its hit before the leave, and the most it is held for one that hasn't, through a cut
// of over a second.
#define SNAP_END_LINGER	4
#define SNAP_END_HOLD	105

// [Kaori-Chani] Whether a kept record is done with, made of `captures` with `told` of them since
// every client it is for had it.
bool ComputeEndDrops(unsigned int captures, unsigned int told);

// [Kaori-Chani] Whether a kept record's capture, `captures` with it, goes out again to a client not
// known to have it: a death event's copies on (ComputeEventDelivery), with no loss waited for.
bool ComputeEndCopies(unsigned int captures);

// [Kaori-Chani] The tic an end's place is dated: that its state began, on which the actor came to
// stand there, however late the record, but not before `heldTic`, the place's a client has.
int ComputeEndTic(int gameTic, int beganTic, int heldTic);

// [Kaori-Chani] The spawn age a kept record tells at `now`: as any record's, but held to `most`
// for one that tells a flight, which a client would otherwise not draw.
unsigned char ComputeEndSpawnAge(int now, int spawnTic, bool bFlown, int most);

// [Kaori-Chani] The jumps in a Death that a kept record tells, as one number: each a digit, 0 not
// taken or which state it named, in a base of its states and one, the first the lowest.
struct SnapEndTurns
{
	unsigned int	value;
	unsigned int	place;	// the next digit's worth, 0 once past the most
	bool			bTold;	// any jump at all
};
#define SNAP_END_TURNS_MOST	0xFFFEu
void ComputeTurnsStart(SnapEndTurns& t);
// [Kaori-Chani] One more told, false for one taken that no longer fits.
bool ComputeTurnsAdd(SnapEndTurns& t, unsigned int taken, unsigned int named);
// [Kaori-Chani] The next one off a number, 0 past its last.
unsigned int ComputeTurnsTake(unsigned int& value, unsigned int named);

// [Kaori-Chani] The way a state went: 0 on to its next, else which of the `n` it names from 1, and
// one past them for a state it doesn't name.
template <typename State>
unsigned int ComputeTurnTo(const State* pTo, const State* pNext, State* const* named, int n)
{
	int k = 0;
	while ((pTo != pNext) && (k < n) && (named[k] != pTo))
		++k;
	return (pTo == pNext) ? 0 : (unsigned int)k + 1;
}

// [Doruk-Aksoy] How each of a path's first `steps` states was left, told as turns, `last` the index past the last jump taken (0 for none), false where a mirror couldn't go the same way.
template <typename State, typename Ops>
bool ComputePathTurns(State* const* path, unsigned int steps, unsigned int count, const Ops& ops,
	SnapEndTurns& t, unsigned int& last)
{
	const int most = 16;
	ComputeTurnsStart(t);
	last = 0;
	for (unsigned int i = 0; i < steps; ++i)
	{
		State* const pTo = (i + 1 < count) ? path[i + 1] : NULL;
		State* named[most];
		const int n = ops.named(path[i], named, most);
		const unsigned int taken = ComputeTurnTo(pTo, ops.next(path[i]), named, n);
		if (taken > (unsigned int)n)
			return false;
		if ((n > 0) && (ComputeTurnsAdd(t, taken, (unsigned int)n) == false))
			return false;
		last = (taken > 0) ? i + 1 : last;
	}
	return true;
}

// [Kaori-Chani] A Death's `count` states told as its turns, false where a mirror couldn't go the
// same way: ops give a state's next and the states it names.
template <typename State, typename Ops>
bool ComputeEndTurns(State* const* path, unsigned int count, const Ops& ops, SnapEndTurns& t)
{
	unsigned int last = 0;
	return ComputePathTurns(path, count, count, ops, t, last) && (count > 0);
}

// [Doruk-Aksoy] Whether a Death that rests in the last of its first tic's `count` states tells its way there: `makes` finds a client effect ahead of its last branch, which its records name alone.
template <typename State, typename Ops, typename Makes>
bool ComputeWayTold(State* const* path, unsigned int count, const Ops& ops, Makes makes,
	SnapEndTurns& t)
{
	unsigned int last = 0;
	if ((count < 2) || (ComputePathTurns(path, count - 1, count, ops, t, last) == false))
		return false;
	bool bMakes = false;
	for (unsigned int i = 0; (i < last) && (bMakes == false); ++i)
		bMakes = makes(path[i]);
	return bMakes;
}

// [Doruk-Aksoy] The states a told way passes from `head` before its last branch, into `out`, and that branch's first, NULL where `most` states don't reach it.
template <typename State, typename Ops>
State* ComputeWayWalk(State* head, unsigned int turns, const Ops& ops, State** out,
	unsigned int most, unsigned int& n)
{
	const int widest = 16;
	State* p = head;
	for (n = 0; (turns != 0) && (p != NULL) && (n < most); )
	{
		State* named[widest];
		const int k = ops.named(p, named, widest);
		const unsigned int taken = (k > 0) ? ComputeTurnsTake(turns, (unsigned int)k) : 0;
		out[n++] = p;
		p = (taken > 0) ? named[taken - 1] : ops.next(p);
	}
	return (turns == 0) ? p : NULL;
}

// [Doruk-Aksoy] Whether a mirror runs a told way with a record's set: once for the tic its Death began, and never for a seed, whose Death is over or old.
bool ComputeWayRuns(bool bSeed, bool bRanOne, int ranTic, int tic);

}} // namespace zx::netsnapshot

#endif // __SNAP_ENDED_COMPUTE_H__
