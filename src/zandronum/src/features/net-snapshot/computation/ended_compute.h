// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: The decisions about an actor's end, a record that says its server destroyed it:
// whether a mirror runs its Death now, and from when it is hidden. Pure: ghostactor.cpp asks it.
//

#ifndef __SNAP_ENDED_COMPUTE_H__
#define __SNAP_ENDED_COMPUTE_H__

#include <stddef.h>		// NULL

#include "features/net-snapshot/computation/clock_compute.h"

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
// [Kaori-Chani] Or where a client left to itself would miss the last frames or make ones that never
// ran, `bTells` for those and for that Death alike.
bool ComputeEndKept(bool bCarried, bool bFlown, bool bTells, bool bRuns);

// [Kaori-Chani] A client runs an actor's last frames, the instant ones up to its Stop, as its plain
// leave comes; a server tells of one removed with this many tics or fewer to go, a leave's longest
// wait, and a client takes one that left this many tics early for one whose stay was cut short.
#define SNAP_LAST_WITHIN	35
#define SNAP_LAST_EARLY		12

// [Kaori-Chani] Whether a leave heard with the newest tic at `newestTic` is of an actor that ran
// out on `overTic`: an item is as likely picked up, so it must have been due.
bool ComputeLastRuns(int overTic, int newestTic, bool bItem);

// [Kaori-Chani] The tic a last frame due on `tic` is dated: not one past the leave's.
int ComputeLastTic(int tic, int newestTic);

// [Kaori-Chani] The tic an actor's walk was over on, where the walk alone says `overTic` and its
// plain leave came the tic after `newestTic`: the first frame in doubt since whose loss the server
// knew of by then may have had that leave, and without one the actor stayed on until this.
// [Kaori-Chani] A death's copies may have held the leave to `heldTic`.
int ComputeLastOver(const SnapHeard& heard, int overTic, int newestTic, int heldTic);

// [Kaori-Chani] What the instant frames an actor may enter from one, by each jump on them, hold.
#define SNAPLAST_STOPS	1u
#define SNAPLAST_MAKES	2u
#define SNAPLAST_JUMPS	4u

// [Kaori-Chani] Whether a server notes the way through them, as a client can't work it out: with a
// jump on it, or a branch that led there.
bool ComputeLastNoted(unsigned int found, bool bBranched);

// [Kaori-Chani] SNAPLAST_* of the instant frames from `pFrom`, itself one: ops give a state's next,
// those it names, whether it is instant, and whether a client makes something of it.
template <typename State, typename Ops>
unsigned int ComputeLastFound(State* pFrom, const Ops& ops)
{
	const int most = 64, targets = 16;
	State* seen[most];
	State* named[targets];
	int count = 0;
	unsigned int found = 0;
	const auto add = [&](State* p)
	{
		int k = 0;
		while ((k < count) && (seen[k] != p))
			++k;
		if ((k == count) && (count < most) && ops.instant(p))
			seen[count++] = p;
	};
	add(pFrom);
	for (int i = 0; i < count; ++i)
	{
		State* const pNext = ops.next(seen[i]);
		const int n = ops.named(seen[i], named, targets);
		found |= (ops.makes(seen[i]) ? SNAPLAST_MAKES : 0u) | ((n > 0) ? SNAPLAST_JUMPS : 0u)
			| ((pNext == NULL) ? SNAPLAST_STOPS : 0u);
		if (pNext != NULL)
			add(pNext);
		for (int k = 0; k < n; ++k)
			if (named[k] != NULL)
				add(named[k]);
	}
	return found;
}

// [Kaori-Chani] The tics from now to the Stop an actor in `p` for `left` more runs to, each state
// on the way visited with the tics to it; -1 past `most`, where it rests, or where a client can't
// tell the way on from a state (ops.passes), as after a jump of no synced draw or a server's own.
template <typename State, typename Ops, typename Visit>
int ComputeLastLeft(State* p, int left, int most, const Ops& ops, Visit visit)
{
	int at = left;
	int walked = 0;
	State* pOn = NULL;
	for (State* q = ops.next(p); (at >= 0) && (q != NULL); q = pOn)
	{
		const int stay = ops.tics(q);
		if ((++walked > 64) || (at > most) || (stay < 0) || (ops.passes(q, at, pOn) == false))
			return -1;
		visit(q, at);
		at += stay;
	}
	return (at <= most) ? at : -1;
}

// [Doruk-Aksoy] Whether one SetState entering `p` runs on to its Stop, which destroys the actor: every state on the way is one it passes (asked once each, in order), a chain past `most` taken as a loop that rests.
template <typename State, typename Next, typename Passes>
bool ComputeDeadEnds(State* p, int most, Next next, Passes passes)
{
	for (int n = 0; p != NULL; p = next(p))
		if ((passes(p) == false) || (++n > most))
			return false;
	return true;
}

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
