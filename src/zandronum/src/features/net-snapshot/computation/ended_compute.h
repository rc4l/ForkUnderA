// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: The decisions about an actor's end, a record that says its server destroyed it:
// whether a mirror runs its Death now, and from when it is hidden. Pure: ghostactor.cpp asks it.
//

#ifndef __SNAP_ENDED_COMPUTE_H__
#define __SNAP_ENDED_COMPUTE_H__

#include <stddef.h>		// NULL

#include "basictypes.h"		// [MGOOOOOO] fixed_t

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
// [Kaori-Chani] And whether a jump on them is one no client can draw, with something it makes and a
// Stop within SNAP_WAY_MOST tics, timed frames between them or not.
#define SNAPLAST_BLIND	8u
#define SNAPLAST_NEAR	16u

// [Kaori-Chani] The tics back a server tells an actor's way from, past a jump no client can draw:
// as long as a client may not have heard of the tic, but no fewer than the least, as an ack doesn't
// say its mirror was visited on it, and no more than the most.
#define SNAP_WAY_LEAST	4
#define SNAP_WAY_MOST	35

// [Kaori-Chani] Whether a server notes the way through them, as a client can't work it out: with a
// jump on it, or a branch that led there.
bool ComputeLastNoted(unsigned int found, bool bBranched);

// [MGOOOOOO] Whether a server tells the last frames of one that ran out one by one, as a mirror would make them at its last record's place and angle, go on down a way the actor left unnoted, or not get through them (bPasses).
bool ComputeLastTold(bool bMoved, bool bBranched, bool bNoted, bool bPasses);

// [MGOOOOOO] Whether an actor stands further than SNAPLAST_REACH from where its place and velocity a tic ago lead, on any axis, so a wall or something else put it there.
#define SNAPLAST_REACH		8
bool ComputeLastMoved(const fixed_t* was, const fixed_t* vel, const fixed_t* at);

// [Kaori-Chani] Whether it notes the way on through later tics too, from a jump no client can draw,
// `bDrawn` whether clients draw any.
bool ComputeWayNoted(unsigned int found, bool bDrawn);

// [Kaori-Chani] Whether the way noted on a tic is still told of an actor that ends on `now`,
// `bDoubt` for a client that may not have heard of that tic.
bool ComputeWayKept(int notedTic, int now, bool bDoubt);

// [Kaori-Chani] Whether the frames from `pFrom`, by any jump on them, make something on a client
// and reach a Stop within `most` tics, `ops.stay` the tics a state rests, -1 for good.
template <typename State, typename Ops>
bool ComputeWayEnds(State* pFrom, int most, const Ops& ops)
{
	const int room = 64, targets = 16;
	State* seen[room] = { pFrom };
	State* named[targets];
	int at[room] = { 0 };
	int count = 1;
	bool bMakes = false, bStops = false, bAgain = true;
	const auto enter = [&](State* p, int tic)
	{
		int k = 0;
		while ((k < count) && (seen[k] != p))
			++k;
		if ((tic > most) || (k == room) || ((k < count) && (at[k] <= tic)))
			return;
		bAgain = true;
		count = (k == count) ? k + 1 : count;
		seen[k] = p;
		at[k] = tic;
	};
	while (bAgain)
	{
		bAgain = false;
		for (int i = 0; i < count; ++i)
		{
			const int stay = ops.stay(seen[i]);
			State* const pNext = ops.next(seen[i]);
			bMakes = bMakes || ops.makes(seen[i]);
			// [Kaori-Chani] A jump leaves its state as it is entered.
			for (int n = ops.named(seen[i], named, targets), k = 0; k < n; ++k)
				enter(named[k], at[i]);
			if ((stay >= 0) && (pNext != NULL))
				enter(pNext, at[i] + stay);
			bStops = bStops || ((stay >= 0) && (pNext == NULL) && (at[i] + stay <= most));
		}
	}
	return bMakes && bStops;
}

// [Kaori-Chani] SNAPLAST_* of the frames an actor may enter in one tic from `pFrom`, the instant
// ones and, as it is taken on entry, a jump of the timed one after them: ops give a state's next,
// those it names, whether it is instant, whether a client makes something of it, and whether it
// can't draw a jump of it.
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
		if ((k == count) && (count < most))
			seen[count++] = p;
	};
	add(pFrom);
	for (int i = 0; i < count; ++i)
	{
		State* const pNext = ops.next(seen[i]);
		const int n = ops.named(seen[i], named, targets);
		const bool bInstant = ops.instant(seen[i]);
		// [Kaori-Chani] A timed one that names none rests, and its record tells it.
		if ((bInstant == false) && (n == 0))
			continue;
		found |= (ops.makes(seen[i]) ? SNAPLAST_MAKES : 0u) | ((n > 0) ? SNAPLAST_JUMPS : 0u)
			| ((bInstant && (pNext == NULL)) ? SNAPLAST_STOPS : 0u)
			| (ops.blind(seen[i]) ? SNAPLAST_BLIND : 0u);
		if (bInstant && (pNext != NULL))
			add(pNext);
		for (int k = 0; k < n; ++k)
			if (named[k] != NULL)
				add(named[k]);
	}
	return found | (((found & SNAPLAST_JUMPS) && ComputeWayEnds(pFrom, SNAP_WAY_MOST, ops))
		? SNAPLAST_NEAR : 0u);
}

// [Kaori-Chani] The tics from now to the Stop an actor in `p` for `left` more runs to, each state
// on the way visited with the tics to it; -1 past `most`, where it rests, or where a client can't
// tell the way on from a state (ops.passes), as after a jump of no synced draw or a server's own.
// [MGOOOOOO] ops.passes gives the state a jump takes it to, NULL where it goes on by itself, as a frame whose jump is taken is left at once, whatever its stay.
template <typename State, typename Ops, typename Visit>
int ComputeLastLeft(State* p, int left, int most, const Ops& ops, Visit visit)
{
	int at = left;
	int walked = 0;
	for (State* q = ops.next(p); (at >= 0) && (q != NULL); )
	{
		State* pTo = NULL;
		if ((++walked > 64) || (at > most) || (ops.passes(q, at, pTo) == false))
			return -1;
		const int stay = (pTo != NULL) ? 0 : ops.tics(q);
		if (stay < 0)
			return -1;
		visit(q, at);
		at += stay;
		q = (pTo != NULL) ? pTo : ops.next(q);
	}
	return (at <= most) ? at : -1;
}

// [MGOOOOOO] The tics a record ages its state by where its actor has been gone for `gone` of them.
int ComputeLeftAge(int age, int gone);

// [MGOOOOOO] The states an actor leaving `p` enters before it enters `to` on exactly the tic `tic` from then, by ComputeLastLeft's ops, with the tics to each and whether its jump left it at once: how many, or -1 where it comes there on none or another, a client can't tell the way, or they are more than max.
template <typename State, typename Ops>
int ComputeWayOn(State* p, const State* to, int tic, const Ops& ops, const State** pOut, bool* pJumped, int* pAt, int max)
{
	int n = 0;
	int at = 0;
	for (State* q = ops.next(p); q != NULL; )
	{
		if ((q == to) && (at == tic))
			return n;
		State* pTo = NULL;
		if ((n >= max) || (at > tic) || (ops.passes(q, at, pTo) == false))
			return -1;
		pOut[n] = q;
		pJumped[n] = (pTo != NULL);
		pAt[n++] = at;
		const int stay = (pTo != NULL) ? 0 : ops.tics(q);
		if (stay < 0)
			return -1;
		at += stay;
		q = (pTo != NULL) ? pTo : ops.next(q);
	}
	return -1;
}

// [Doruk-Aksoy] Whether one SetState entering `p` runs on to its Stop, which destroys the actor: every state on the way is one it passes (asked once each, in order).
// [MGOOOOOO] However many they are, but for a loop of them, which only a jump leaves.
template <typename State, typename Next, typename Passes>
bool ComputeDeadEnds(State* p, Next next, Passes passes)
{
	State* pMark = p;
	for (unsigned int step = 1, lap = 64; p != NULL; ++step)
	{
		if (passes(p) == false)
			return false;
		p = next(p);
		if ((p != NULL) && (p == pMark))
			return false;
		if (step == lap)
		{
			pMark = p;
			lap *= 2;
		}
	}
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

// [Kaori-Chani] The states an actor went through since a jump no client can draw, oldest first:
// each with the tic it was entered on, the tics it was then to rest, -1 for a random stay, and
// whether a way may be told from it.
#define SNAP_WAY_STATES	128
template <typename State> struct SnapWay
{
	State*			states[SNAP_WAY_STATES];
	int				tics[SNAP_WAY_STATES];
	int				stays[SNAP_WAY_STATES];
	bool			starts[SNAP_WAY_STATES];
	unsigned int	count;
};

// [Kaori-Chani] One more state, the ones before the next start dropped where there is no room.
template <typename State>
void ComputeWayEnter(SnapWay<State>& way, State* p, int tic, int stay, bool bStart)
{
	if (way.count == SNAP_WAY_STATES)
	{
		unsigned int from = 1;
		while ((from < way.count) && (way.starts[from] == false))
			++from;
		way.count -= from;
		for (unsigned int k = 0; k < way.count; ++k)
		{
			way.states[k] = way.states[k + from];
			way.tics[k] = way.tics[k + from];
			way.stays[k] = way.stays[k + from];
			way.starts[k] = way.starts[k + from];
		}
	}
	if ((way.count == 0) && (bStart == false))
		return;
	way.states[way.count] = p;
	way.tics[way.count] = tic;
	way.stays[way.count] = stay;
	way.starts[way.count++] = bStart;
}

// [Kaori-Chani] Whether a mirror told the way from a state dates each as the server did, by the
// tics the one before rests, and knows which it has run: none it checks a jump of itself (ops.own),
// and none further back than the `most` it keeps count of, unless entered again since.
template <typename State, typename Ops>
bool ComputeWayDated(const SnapWay<State>& way, unsigned int from, unsigned int most,
	const Ops& ops)
{
	for (unsigned int k = from; k < way.count; ++k)
	{
		const int on = (k + 1 < way.count) ? way.tics[k + 1] - way.tics[k] : 0;
		if (ops.own(way.states[k]) || ((on > 0) && (way.stays[k] != on)))
			return false;
		const bool bFar = (k + most < way.count);
		unsigned int again = k + 1;
		while (bFar && (again < way.count) && (way.states[again] != way.states[k]))
			++again;
		if (bFar && (again == way.count))
			return false;
	}
	return true;
}

// [Kaori-Chani] Where the way an ended actor's record tells begins, with its turns: the first start
// on a tic `keeps` takes whose way a mirror can go, -1 for none.
template <typename State, typename Keeps, typename Ops>
int ComputeWayFrom(const SnapWay<State>& way, unsigned int most, Keeps keeps, const Ops& ops,
	SnapEndTurns& t)
{
	for (unsigned int i = 0; i < way.count; ++i)
		if (way.starts[i] && keeps(way.tics[i]) && ComputeWayDated(way, i, most, ops)
			&& ComputeEndTurns(way.states + i, way.count - i, ops, t))
			return (int)i;
	return -1;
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

// [MGOOOOOO] The states an end's mirrors run, each as often as they do, to pOut, `most` of them at most: the path it tells, or, where it tells none, the chain from its head; returns how many.
template <typename State, typename Next>
unsigned int ComputeEndStates(State* const* path, unsigned int count, State* pHead, unsigned int most, const Next& next, State** pOut)
{
	unsigned int n = 0;
	for (; (n < count) && (n < most); ++n)
		pOut[n] = path[n];
	for (State* p = (count == 0) ? pHead : NULL; (p != NULL) && (n < most); p = next(p))
		pOut[n++] = p;
	return n;
}

// [MGOOOOOO] What a last record of a way (bWay) that began in an earlier tic, `wayTic`, tells beside its turns, in wayTurns: the tics on to its actor's last, SNAP_END_APART where the server tells that one's frames by themselves (bTold), and SNAP_END_DIED for one that ended dead, a missile no longer in flight; 0 for any other.
#define SNAP_END_APART		0x8000u
#define SNAP_END_DIED		0x4000u
unsigned int ComputeEndSpan(bool bWay, bool bTold, bool bDied, int wayTic, int now);

// [MGOOOOOO] Those tics.
int ComputeSpanTics(unsigned int span);

// [MGOOOOOO] Takes one pState off those `n` states, false where none is left.
template <typename State>
bool ComputeEndTakes(State** states, unsigned int& n, const State* pState)
{
	unsigned int k = 0;
	while ((k < n) && (states[k] != pState))
		++k;
	if (k == n)
		return false;
	states[k] = states[--n];
	return true;
}

}} // namespace zx::netsnapshot

#endif // __SNAP_ENDED_COMPUTE_H__
