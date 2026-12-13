// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: anim_compute.h
//
// Description: The client's animation decisions over states as plain keys:
// the ring of states a mirror entered, which tells a record's resync from a
// jump, the death entry a jump runs from, and the loop census's verdict on a
// shadow against the wire's state.
// [Kaori-Chani] Also a remote player's psprite layer against its record, and a weapon entry's walk.
// [Kaori-Chani] And the appearance walk WalkChain runs (capture.h) over any state key.
// The ring and the verdict are templates on the state key, defined here; the
// engine's key is a state pointer, the tests' an int. ghostactor.cpp
// walks the real states and counts by what these return.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_ANIM_COMPUTE_H__
#define __SNAP_ANIM_COMPUTE_H__

//*****************************************************************************
//	MIRROR SPAWN RING

// The states a mirror entered, telling a resync from a jump, by any key
// compared by == (the engine's const FState*).
static const unsigned int SNAP_MS_RING = 16;
static const int SNAP_MS_SLACK = 4;			// tics a mirror may predict early
static const int SNAP_MS_BEHIND = 8;		// tics past a record's age a mirror may run behind

template <typename State> struct SnapMsEntry
{
	State			state;
	int				tic;
};
template <typename State> struct SnapMsRing
{
	typedef State		Key;
	SnapMsEntry<State>	e[SNAP_MS_RING];	// one per state change, newest at head
	unsigned int		head, count;
};

namespace zx { namespace netsnapshot {

// A state entered again keeps one entry, with the latest tic.
template <typename State>
inline void ComputeMsPush(SnapMsRing<State> & ring,
	typename SnapMsRing<State>::Key state, int tic)
{
	if ((ring.count > 0) && (ring.e[ring.head].state == state))
	{
		ring.e[ring.head].tic = tic;
		return;
	}
	ring.head = (ring.count == 0) ? 0 : (ring.head + 1) % SNAP_MS_RING;
	ring.e[ring.head].state = state;
	ring.e[ring.head].tic = tic;
	if (ring.count < SNAP_MS_RING)
		++ring.count;
}

// A resync: the ring entered wire no earlier than its longest duration and
// the slack before recTic, or at any tic where longest is -1 (it never ends).
template <typename State>
inline bool ComputeMsResync(const SnapMsRing<State> & ring,
	typename SnapMsRing<State>::Key wire, int longest, int recTic)
{
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		const SnapMsEntry<State>& e = ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
		if ((e.state == wire) && ((longest < 0) || (e.tic >= recTic - longest - SNAP_MS_SLACK)))
			return true;
	}
	return false;
}

// The oldest entry, of a ring that must not be empty.
template <typename State>
inline const SnapMsEntry<State> & ComputeMsOldest(const SnapMsRing<State> & ring)
{
	return ring.e[(ring.head + SNAP_MS_RING - (ring.count - 1)) % SNAP_MS_RING];
}

// [Kaori-Chani] The tics an early jump test lets a record's state be reached in: its age, the
// behind test's tics or the slack if larger, and the tics the advance about to run owes.
int ComputeMsEarlyBudget(int ageTics, int owedTics);

// [Kaori-Chani] Whether a mirror's advance runs its spawners ahead of a record waiting to be set:
// not when the record names a known state no seed, rest, resync or reach explains, a jump.
bool ComputeMsAdvanceSpawns(bool recordPending, bool wireKnown, bool seeded, bool restsAhead,
	bool resyncs, bool reachable);

// [Kaori-Chani] Whether the early test reads a ring as seeded: re-seeded by a gap, as a fresh
// ring's seed is its start, empty on a new mirror's first frames or never left by one loop.
bool ComputeMsEarlySeeded(bool seed, bool fresh);

// [Kaori-Chani] Whether a record reads a ring as seeded and spawns nothing: re-seeded by a gap,
// or seeded this tic, as a fresh ring seeded earlier has followed the server since its mirror came.
bool ComputeMsRecordSeeded(bool seed, bool fresh, bool seededThisTic);

// [Kaori-Chani] One state of a death entry's walk to a record's named state: it lands there, passes
// on as a zero-tic state, or ends the walk as a timed state or past the step limit.
enum SnapMsEntryStep { SNAP_MS_STEP_LANDS, SNAP_MS_STEP_PASSES, SNAP_MS_STEP_OFF };

// [Kaori-Chani] The most zero-tic states a death entry's walk passes, as the dead-end test's guard.
static const int SNAP_MS_ENTRY_STEPS = 64;

// [Kaori-Chani] The walk's verdict on its step-th state, the named one or not, by its duration.
SnapMsEntryStep ComputeMsEntryStep(bool named, int tics, int ticRange, int step);

// [Kaori-Chani] Which death entry a jump to its named state runs from: the first listed whose walk
// lands there, or -1 for none.
int ComputeMsDeathEntry(const bool* lands, int count);

// [Kaori-Chani] A missile's death entries as misc bits 13-14 carry them, Death's being 0.
enum SnapDeathEntry
{
	SNAPDEATH_DEATH = 0,
	SNAPDEATH_EXTREME = 1,
	SNAPDEATH_CRASH = 2,
	SNAPDEATH_BURROWEND = 3
};

// [Kaori-Chani] Which entry an explosion's next state is, Death's first, as a Death.Extreme a class
// lacks finds its Death.
int ComputeDeathEntry(bool isDeath, bool isExtreme, bool isCrash, bool isBurrowEnd);

}} // namespace zx::netsnapshot

//*****************************************************************************
//	LOOP CENSUS

// The census's gap buckets: <100 ms, <250, <500, <1 s, 1 s and over.
#define SNAP_SHADOW_BUCKETS		5

namespace zx { namespace netsnapshot {

// The bucket of an entity's own update gap, in server tics at 28.57 ms each.
unsigned int ComputeShadowBucket(int gapTics);

}} // namespace zx::netsnapshot

// How far each walk follows a chain: Doom chains loop, so an unbounded walk
// always finds the state and reports a fiction.
#define SNAP_SHADOW_WALK		8

// The shadow's verdict against the wire's state, in the census's column order.
enum
{
	SNAP_SHADOW_EXACT,		// on the wire's state
	SNAP_SHADOW_BEHIND,		// the wire's state is ahead on the shadow's chain
	SNAP_SHADOW_AHEAD,		// the shadow's state is ahead on the wire's chain
	SNAP_SHADOW_OFF,		// neither reaches the other in SNAP_SHADOW_WALK steps
	SNAP_SHADOW_OUTCOMES
};

namespace zx { namespace netsnapshot {

// The verdict on a shadow at `shadow` against the wire's state, walking
// each chain with `next` (State() at a chain's end).
template <typename State, typename Next>
inline int ComputeShadowVerdict(State shadow, State wire, Next next)
{
	if (shadow == wire)
		return SNAP_SHADOW_EXACT;
	State p = shadow;
	for (unsigned int k = 0; (k < SNAP_SHADOW_WALK) && (p != State()); ++k)
	{
		p = next(p);
		if (p == wire)
			return SNAP_SHADOW_BEHIND;
	}
	p = wire;
	for (unsigned int k = 0; (k < SNAP_SHADOW_WALK) && (p != State()); ++k)
	{
		p = next(p);
		if (p == shadow)
			return SNAP_SHADOW_AHEAD;
	}
	return SNAP_SHADOW_OFF;
}

// How far ComputeTerminalHold walks the previous wire state's chain, as ghost_RestsAhead does.
#define SNAP_TERMINAL_WALK		64

// [Doruk-Aksoy] Whether a mirror resting in a final state the wire's leads to holds there, which it does while the wire runs forward along the chain the server was already on toward that rest, and not once the server went back up it (code re-entering a sequence, as a walking player's PlayRunning enters See again from Spawn).
template <typename State, typename Next, typename Final>
inline bool ComputeTerminalHold(bool restsAhead, State rest, State prevWire, State wire, Next next, Final isFinal)
{
	if (restsAhead == false)
		return false;
	if (prevWire == wire)
		return true;
	// [Doruk-Aksoy] The previous wire was on the rest's chain if it was the rest itself, which a rest ending in Stop never reaches again, or led to it.
	bool bPrevLeads = (prevWire == rest);
	State p = prevWire;
	for (unsigned int k = 0; (bPrevLeads == false) && (k < SNAP_TERMINAL_WALK) && (p != State()); ++k)
	{
		p = next(p);
		bPrevLeads = (p == rest);
	}
	if (bPrevLeads == false)
		return true;
	p = prevWire;
	for (unsigned int k = 0; (k < SNAP_TERMINAL_WALK) && (p != State()) && (isFinal(p) == false); ++k)
	{
		p = next(p);
		if (p == wire)
			return true;
	}
	return false;
}

}} // namespace zx::netsnapshot

//*****************************************************************************
//	PSPRITE RECORDS

// [Kaori-Chani] A remote player's layer against a psprite record: on its state, behind it, ahead
// of it, or neither in reach, a jump.
enum { SNAP_PSPR_SAME, SNAP_PSPR_BEHIND, SNAP_PSPR_AHEAD, SNAP_PSPR_JUMP };

// [Kaori-Chani] The most tics of a record's age a layer's walks are bounded by, as a mirror's
// advance clamp.
static const int SNAP_PSPR_MAXAGE = 8;

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The tics a layer on `from` with `ticsLeft` there takes to enter `to` along `next`,
// or -1 for a chain that ends, holds or runs past `budget` first.
template <typename State, typename Next, typename Tics>
inline int ComputePsprReach(State from, int ticsLeft, State to, int budget, Next next, Tics tics)
{
	if ((from == State()) || (ticsLeft < 0))
		return -1;
	int spent = ticsLeft;
	State p = from;
	for (int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (spent <= budget); ++n)
	{
		p = next(p);
		if (p == State())
			return -1;
		if (p == to)
			return spent;
		if (tics(p) < 0)
			return -1;
		spent += tics(p);
	}
	return -1;
}

// [Kaori-Chani] A layer's verdict on a record, each way's reach bounded by the record's capped age
// and a tic's slack, the shorter winning and a tie reading as ahead.
template <typename State, typename Next, typename Tics>
inline int ComputePsprVerdict(State local, int localTics, State rec, int recTics, int ageTics,
	Next next, Tics tics)
{
	if (local == rec)
		return SNAP_PSPR_SAME;
	const int age = (ageTics < 0) ? 0 : (ageTics > SNAP_PSPR_MAXAGE) ? SNAP_PSPR_MAXAGE : ageTics;
	const int ahead = ComputePsprReach(rec, recTics, local, age + 1, next, tics);
	const int behind = ComputePsprReach(local, localTics, rec, age + 1, next, tics);
	if ((ahead >= 0) && ((behind < 0) || (ahead <= behind)))
		return SNAP_PSPR_AHEAD;
	return (behind >= 0) ? SNAP_PSPR_BEHIND : SNAP_PSPR_JUMP;
}

// [Kaori-Chani] The zero-tic states an entry label's chain passes before it lands on `rec`, or -1
// where a timed state, the chain's end or the step limit comes first.
template <typename State, typename Next, typename Tics>
inline int ComputePsprEntryWalk(State entry, State rec, Next next, Tics tics)
{
	State p = entry;
	for (int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (p != State()); ++n)
	{
		if (p == rec)
			return n;
		if (tics(p) != 0)
			return -1;
		p = next(p);
	}
	return -1;
}

//*****************************************************************************
//	THE APPEARANCE WALK

// [Kaori-Chani] What a walk crossed or stopped on, and its step bound.
#define SNAP_WALK_RNG		1	// crossed a state whose duration is random
#define SNAP_WALK_HELD		4	// stopped on a state it can never leave
#define SNAP_WALK_CAPPED	8	// hit the step bound; the result is not a landing
static const int SNAP_WALK_MAX_STEPS = 64;	// chains are cyclic; zero-tic states free-run

// [Kaori-Chani] A state's tics as SetState gives them where the skill scales its Fast or Slow
// (AActor::GetTics): Fast halved, rounding up, else Slow doubled.
int ComputeWalkTics(int tics, bool bFastState, bool bSlowState, bool bFast, bool bSlow);

// [Kaori-Chani] Exactly elapsedTics on from a state with ticsRemaining left (negative, held), the
// landing returned, a null key where the chain ends; bFast and bSlow are the skill's scaling.
template <typename State, typename Ops>
inline State ComputeWalkChain(State from, int ticsRemaining, int elapsedTics, bool bFast,
	bool bSlow, int & flags, const Ops & ops)
{
	flags = 0;
	int steps = 0;
	if (from != State())
	{
		int remaining = ticsRemaining;
		int left = (elapsedTics > 0) ? elapsedTics : 0;
		for (; steps < SNAP_WALK_MAX_STEPS; ++steps)
		{
			if (remaining < 0)
			{
				flags |= SNAP_WALK_HELD;
				break;
			}
			if (left < remaining)
				break;
			left -= remaining;
			from = ops.Next(from);
			if (from == State())
				break;
			if (ops.Range(from) != 0)
				flags |= SNAP_WALK_RNG;
			const int tics = ComputeWalkTics(ops.Tics(from), ops.Fast(from), ops.Slow(from),
				bFast, bSlow);
			remaining = (tics < 0) ? -1 : tics;
		}
	}
	if (steps >= SNAP_WALK_MAX_STEPS)
		flags |= SNAP_WALK_CAPPED;
	return from;
}

}} // namespace zx::netsnapshot

#endif // __SNAP_ANIM_COMPUTE_H__
