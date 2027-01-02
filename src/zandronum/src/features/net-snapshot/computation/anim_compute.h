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

#include <cstdint>

//*****************************************************************************
//	MIRROR SPAWN RING

// The states a mirror entered, telling a resync from a jump, by any key
// compared by == (the engine's const FState*).
static const unsigned int SNAP_MS_RING = 16;
static const int SNAP_MS_SLACK = 4;			// tics a mirror may predict early
// [Kaori-Chani] The most tics a mirror makes up at once, running all it passes (A13), and the most
// one may be owed and still be skipped by the rotor.
static const int SNAP_STALL_MOST = 64, SNAP_FAR_OWED_MOST = 8;
static const int SNAP_MS_BEHIND = 8;		// tics past a record's age a mirror may run behind
static const int SNAP_MS_CATCHUP = 16;		// tics a record walks a mirror its clamp left short
// [Kaori-Chani] The most tics +RANDOMIZE takes off a missile's first stay, P_CheckMissileSpawn's
// random & 3 (c44d14).
static const int SNAP_MS_SPAWN_CUT = 3;
// [Kaori-Chani] An entry's ranClock where its state never ran, before any server tic (c44d11).
static const int SNAP_MS_NORUN = -0x7fffffff;

template <typename State> struct SnapMsEntry
{
	State			state;
	int				tic;
	// [Kaori-Chani] The server tic its mirror's draw clock entered it on.
	int				clock;
	// [Kaori-Chani] Whether it was entered with its actions run, or a run of it already made.
	bool			ran;
	// [Kaori-Chani] The newest server tic its actions ran on, kept through re-entries (c44d11).
	int				ranClock;
	bool			told;		// [MGOOOOOO] a run the server told of by itself (ComputeMsPushTold)
	int				ranBefore;	// [MGOOOOOO] the ranClock its newest run took the place of
	// [Doruk-Aksoy] Its place in its server tic (the carry before entry, higher earlier), and its newest run's.
	int				pos;
	int				ranPos;
};
template <typename State> struct SnapMsRing
{
	typedef State		Key;
	SnapMsEntry<State>	e[SNAP_MS_RING];	// one per state change, newest at head
	unsigned int		head, count;
};
// [Kaori-Chani] A resync's replay: the states its ring entered from the matched one on, oldest
// first, each with whether it ran, taken in turn as the mirror enters them again.
template <typename State> struct SnapMsReplay
{
	State			state[SNAP_MS_RING];
	bool			ran[SNAP_MS_RING];
	unsigned int	next, count;
};

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] A place in the tic no caller knows: a push keeps the entry's own, a run-once check judges by whole tics.
static const int SNAP_MS_NOPOS = -1;

// [Doruk-Aksoy] Whether a run at ranClock and ranPos stands at or after an entry at clock and pos, a higher place being earlier in its tic.
inline bool ComputeMsRanAtOrAfter(int ranClock, int ranPos, int clock, int pos)
{
	if (pos == SNAP_MS_NOPOS)
		return ranClock >= clock;
	return (ranClock > clock) || ((ranClock == clock) && (ranPos <= pos));
}

// A state entered again keeps one entry, with the latest tic.
// [Kaori-Chani] And the latest server tic, keeping the entry's run only for the same server tic.
// [Doruk-Aksoy] And the same place in it, where pos is known.
template <typename State>
inline void ComputeMsPush(SnapMsRing<State> & ring,
	typename SnapMsRing<State>::Key state, int tic, int clock = 0, bool ran = false,
	int pos = SNAP_MS_NOPOS)
{
	if ((ring.count > 0) && (ring.e[ring.head].state == state))
	{
		SnapMsEntry<State>& head = ring.e[ring.head];
		const int at = (pos == SNAP_MS_NOPOS) ? head.pos : pos;
		head.ran = ((head.clock == clock) && (head.pos == at)) ? (head.ran || ran) : ran;
		head.tic = tic;
		head.clock = clock;
		head.pos = at;
		if (ran && !ComputeMsRanAtOrAfter(head.ranClock, head.ranPos, clock, at))
		{
			head.ranBefore = head.ranClock;
			head.ranClock = clock;
			head.ranPos = at;
		}
		else if (ran && head.told && (clock < head.ranClock) && (clock > head.ranBefore))
			head.ranBefore = clock;
		return;
	}
	ring.head = (ring.count == 0) ? 0 : (ring.head + 1) % SNAP_MS_RING;
	ring.e[ring.head].state = state;
	ring.e[ring.head].tic = tic;
	ring.e[ring.head].clock = clock;
	ring.e[ring.head].ran = ran;
	ring.e[ring.head].ranClock = ran ? clock : SNAP_MS_NORUN;
	ring.e[ring.head].ranBefore = SNAP_MS_NORUN;
	ring.e[ring.head].told = false;
	ring.e[ring.head].pos = (pos == SNAP_MS_NOPOS) ? 0 : pos;
	ring.e[ring.head].ranPos = ring.e[ring.head].pos;
	if (ring.count < SNAP_MS_RING)
		++ring.count;
}

// [MGOOOOOO] Enters a run the server told of by itself, so that the mirror's walk doesn't make it again.
template <typename State>
inline void ComputeMsPushTold(SnapMsRing<State> & ring, typename SnapMsRing<State>::Key state, int tic, int clock)
{
	ComputeMsPush(ring, state, tic, clock, true);
	ring.e[ring.head].told = true;
}

// [MGOOOOOO] And one the mirror's walk had made already, in its newest entry of that state.
template <typename State>
inline void ComputeMsMarkTold(SnapMsRing<State> & ring, typename SnapMsRing<State>::Key state)
{
	unsigned int k = 0;
	while ((k < ring.count) && (ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING].state != state))
		++k;
	if (k < ring.count)
		ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING].told = true;
}

// [MGOOOOOO] Lets go of those runs as the actor's end comes, whose own runs the server told none of, and not of the laps before them.
template <typename State>
inline void ComputeMsForgetTold(SnapMsRing<State> & ring)
{
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		SnapMsEntry<State>& e = ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
		e.ran = e.ran && (e.told == false);
		e.ranClock = e.told ? e.ranBefore : e.ranClock;
		e.ranPos = e.told ? 0 : e.ranPos;
		e.told = false;
	}
}

// [Kaori-Chani] The ring's k-th newest entry, 0 the newest, of a ring holding more than k.
template <typename State>
inline const SnapMsEntry<State> & ComputeMsEntryAt(const SnapMsRing<State> & ring, unsigned int k)
{
	return ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
}

// A resync: the ring entered wire no earlier than its longest duration and
// the slack before recTic, or at any tic where longest is -1 (it never ends).
// [Kaori-Chani] Returns the newest such entry's place, 0 for the newest, or -1 for none.
template <typename State>
inline int ComputeMsResyncAt(const SnapMsRing<State> & ring,
	typename SnapMsRing<State>::Key wire, int longest, int recTic)
{
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		const SnapMsEntry<State>& e = ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
		if ((e.state == wire) && ((longest < 0) || (e.tic >= recTic - longest - SNAP_MS_SLACK)))
			return (int)k;
	}
	return -1;
}

// [Kaori-Chani] The ring's entry of wire on the very tic a record tells, -1 for none: the same lap
// of its loop, whatever laps the mirror went since.
template <typename State>
inline int ComputeMsEntryOn(const SnapMsRing<State> & ring, typename SnapMsRing<State>::Key wire,
	int entryTic)
{
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		const SnapMsEntry<State>& e = ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
		if ((e.state == wire) && (e.clock == entryTic))
			return (int)k;
	}
	return -1;
}

// [Kaori-Chani] Whether the ring holds a resync's entry (ComputeMsResyncAt).
template <typename State>
inline bool ComputeMsResync(const SnapMsRing<State> & ring,
	typename SnapMsRing<State>::Key wire, int longest, int recTic)
{
	return ComputeMsResyncAt(ring, wire, longest, recTic) >= 0;
}

// [Kaori-Chani] Whether a resync's entry, made on server tic clock, is the record's own on
// recClock, not a loop's earlier one: within the state's longest stay and the slack, under its lap.
bool ComputeMsSameRun(int clock, int recClock, int longest, int lap);

// [Kaori-Chani] The tics a freezer held between a ring's entry on `clock` and a record's on
// recClock, `apart` tics that ran apart: to take off the record's, below 0 where it is the earlier.
int ComputeMsHeldBetween(int clock, int recClock, int apart);

// The oldest entry, of a ring that must not be empty.
template <typename State>
inline const SnapMsEntry<State> & ComputeMsOldest(const SnapMsRing<State> & ring)
{
	return ring.e[(ring.head + SNAP_MS_RING - (ring.count - 1)) % SNAP_MS_RING];
}

// [Kaori-Chani] Fills replay with the ring's entries from the k-th newest on, as a resync to it
// sets its mirror back to enter them again, a k of -1 leaving nothing to replay.
template <typename State>
inline void ComputeMsReplayFrom(const SnapMsRing<State> & ring, int k,
	SnapMsReplay<State> & replay)
{
	replay.next = 0;
	replay.count = 0;
	for (int j = k; j >= 0; --j)
	{
		const SnapMsEntry<State>& e = ComputeMsEntryAt(ring, (unsigned int)j);
		replay.state[replay.count] = e.state;
		replay.ran[replay.count] = e.ran;
		++replay.count;
	}
}

// [Kaori-Chani] The newest server tic the ring ran state's actions on, in any of its entries,
// SNAP_MS_NORUN where it holds no run of it (c44d11).
template <typename State>
inline int ComputeMsRanClock(const SnapMsRing<State> & ring, typename SnapMsRing<State>::Key state)
{
	int ranClock = SNAP_MS_NORUN;
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		const SnapMsEntry<State>& e = ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
		if ((e.state == state) && (e.ranClock > ranClock))
			ranClock = e.ranClock;
	}
	return ranClock;
}

// [MGOOOOOO] In how many of its entries the ring ran state's actions on server tic clock last, as a loop of parts of a tic is in one more than once.
template <typename State>
inline int ComputeMsRunsOn(const SnapMsRing<State> & ring, typename SnapMsRing<State>::Key state, int clock)
{
	int runs = 0;
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		const SnapMsEntry<State>& e = ComputeMsEntryAt(ring, k);
		runs += ((e.state == state) && (e.ranClock == clock)) ? 1 : 0;
	}
	return runs;
}

// [Kaori-Chani] Whether a mirror runs state's actions on server tic clock: not at or before a tic
// its ring ran it on, nor where its replay holds it next as run or its ring ran it within slack.
// [Doruk-Aksoy] With pos, the entry's place in its tic tells two entries of one tic apart, as a fraction of a tic laps a loop more than once a tic.
template <typename State>
inline bool ComputeMsRunOnce(const SnapMsRing<State> & ring, SnapMsReplay<State> & replay,
	typename SnapMsRing<State>::Key state, int clock, int slack, int pos = SNAP_MS_NOPOS)
{
	// [Kaori-Chani] A state's runs go forward in server tics, a lap a stale record sets it back by
	// included, so one at or before its newest run is that run again (c44d11).
	bool bRanSince = false;
	for (unsigned int k = 0; (k < ring.count) && (bRanSince == false); ++k)
	{
		const SnapMsEntry<State>& e = ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
		// [MGOOOOOO] A run the server told of is of its own tic alone, as the walk may owe the laps before it still.
		bRanSince = (e.state == state) && (e.ranClock != SNAP_MS_NORUN)
			&& (e.told ? ((e.ranClock == clock) || (e.ranBefore >= clock)) : ComputeMsRanAtOrAfter(e.ranClock, e.ranPos, clock, pos));
	}
	if (replay.next < replay.count)
	{
		if (replay.state[replay.next] == state)
			return (replay.ran[replay.next++] == false) && (bRanSince == false);
		replay.next = 0;
		replay.count = 0;
	}
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		const SnapMsEntry<State>& e = ring.e[(ring.head + SNAP_MS_RING - k) % SNAP_MS_RING];
		if ((e.state == state) && e.ran && (e.clock >= clock - slack) && (e.clock <= clock + slack)
			&& ((pos == SNAP_MS_NOPOS) || (slack > 0) || (e.pos == pos)))
			return false;
	}
	return (bRanSince == false);
}

// [MGOOOOOO] The angle or pitch a run of frames that turns its actor began at, to end at `end`, from where the same turns take one that begins there: a step on for each relative turn, `end` again after one that sets.
template <typename Angle>
inline Angle ComputeRunStart(Angle end, Angle turnedFromEnd)
{
	return (Angle)(end - (turnedFromEnd - end));
}

// [MGOOOOOO] The angle or pitch to begin such a run at by `now`, told on game tic toldTic: `now` itself where that is no later than the tic the run was made on, as a branch's event brings none, else where the run that ended there began.
template <typename Angle>
inline Angle ComputeRunFrom(Angle now, Angle turnedFromNow, int toldTic, int runTic)
{
	return (toldTic <= runTic) ? now : ComputeRunStart(now, turnedFromNow);
}

// [MGOOOOOO] Whether a mirror's walk is past the tic the server told its actor ended on (overTic, 0 for none), where it runs nothing.
bool ComputeMsPastEnd(int overTic, int tic);

// [MGOOOOOO] Whether a walk's step onto `tic` counts as run, one held for a jump or past that end having spawned nothing.
bool ComputeMsStepRan(bool bHeld, int overTic, int tic);

// [Kaori-Chani] Whether a ring starts over: a new one, a mirror not animated till now, or a gap of
// over SNAP_MS_CATCHUP tics, but for one all in this frame, `frameTics`, as the whole client stood
// still, with the server up to SNAP_STALL_MOST tics on, `behind`.
bool ComputeMsRingRestarts(bool made, bool animated, int gap, int frameTics, int behind);

// [Kaori-Chani] Whether a ring that starts over takes its next record as a seed: not one whose
// mirror rests, `rests`, on the state its record still names, `told`, as it missed nothing.
bool ComputeMsRestartSeeds(bool made, bool rests, bool told);

// [MGOOOOOO] Takes one run into `kept`; one the server told of still stands for its own tic alone, with the lap before it, as the server may tell of it only now.
template <typename State>
inline void ComputeMsKeepRun(const SnapMsEntry<State> & e, SnapMsRing<State> & kept)
{
	ComputeMsPush(kept, e.state, e.tic, e.ranClock, true, e.ranPos);
	SnapMsEntry<State>& last = kept.e[kept.head];
	if (last.ranClock == e.ranClock)
	{
		last.told = last.told || e.told;
		last.ranBefore = (last.ranBefore > e.ranBefore) ? last.ranBefore : e.ranBefore;
	}
}

// [MGOOOOOO] Moves a run the server told of into `kept` where an entry of `state` is about to push it out, as a walk of many tics hasn't come to its tic yet and would make it again.
template <typename State>
inline void ComputeMsSpareTold(const SnapMsRing<State> & ring, SnapMsRing<State> & kept,
	typename SnapMsRing<State>::Key state)
{
	if ((ring.count < SNAP_MS_RING) || (ComputeMsEntryAt(ring, 0).state == state))
		return;
	const SnapMsEntry<State>& oldest = ComputeMsEntryAt(ring, SNAP_MS_RING - 1);
	if (oldest.told)
		ComputeMsKeepRun(oldest, kept);
}

// [Kaori-Chani] Takes a ring's runs into `kept`, oldest first, as the ring starts over or its
// mirror goes, which holds the newest SNAP_MS_RING of them.
template <typename State>
inline void ComputeMsKeepRuns(const SnapMsRing<State> & ring, SnapMsRing<State> & kept)
{
	for (unsigned int k = ring.count; k > 0; --k)
	{
		const SnapMsEntry<State>& e = ComputeMsEntryAt(ring, k - 1);
		if (e.ranClock != SNAP_MS_NORUN)
			ComputeMsKeepRun(e, kept);
	}
}

// [Doruk-Aksoy] features/subtic: the place in its tic ComputeMsRunOnce takes for an entry, none for the state a record rests in, as the record tells its tic alone and the place its set enters at is not the server's.
int ComputeMsEntryPlace(bool recordRests, int entered);

// [Kaori-Chani] ComputeMsRunOnce's slack for a state whose entries stand shortest tics apart:
// under that and at most the early slack, which a state that never ends takes.
int ComputeMsRunSlack(int shortest);

// [Kaori-Chani] The tics an early jump test lets a record's state be reached in: its age, the
// behind test's tics or the slack if larger, and the tics the advance about to run owes.
int ComputeMsEarlyBudget(int ageTics, int owedTics);

// [Kaori-Chani] The tics a mirror's state has left for the behind test, none where it names no
// jump, as the server may have cut it short by a call a mirror skips, such as A_SetTics.
int ComputeMsBehindTicsLeft(bool bJumps, int ticsLeft);

// [Kaori-Chani] Whether a mirror's advance runs its spawners ahead of a record waiting to be set:
// not when the record names a known state no seed, rest, resync or reach explains, a jump.
bool ComputeMsAdvanceSpawns(bool recordPending, bool wireKnown, bool seeded, bool restsAhead,
	bool resyncs, bool reachable);

// [Kaori-Chani] Whether the early test reads a ring as seeded: re-seeded by a gap, as a fresh
// ring's seed is its start, empty on a new mirror's first frames or never left by one loop.
bool ComputeMsEarlySeeded(bool seed, bool fresh);

// [Kaori-Chani] Whether a record reads a ring as seeded and spawns nothing: re-seeded by a gap,
// or seeded this tic, as a fresh ring seeded earlier has followed the server since its mirror came.
// [Kaori-Chani] A re-seeded one has too for a state entered past the newest tic it was seeded on,
// `seedClock`; entryTic is INT_MIN where the record can't say.
bool ComputeMsRecordSeeded(bool seed, bool fresh, bool seededThisTic, int entryTic, int seedClock);

// [Kaori-Chani] The tics a record walks a mirror at clockTic before setting it, to the tic before
// its entry, none where it is there or past or further than SNAP_MS_CATCHUP short (c44d6).
int ComputeMsCatchUpTics(int clockTic, int entryTic);

// [Kaori-Chani] Whether a record steps a mirror into its state at the entry from the tic before,
// its next step's chain or a synced draw landing there, whatever its tics left (c44d7).
bool ComputeMsDrawsHeld(int clockTic, int entryTic, bool bLands);

// [Kaori-Chani] Whether the early test's hold takes a step, only one past the tic the record's
// entry confirms, as the server ran every step up to that (c44d7).
bool ComputeMsStepHeld(bool bHold, int stepTic, int confirmed);

// [Kaori-Chani] The last tic a record's walk runs steps to: before its death chain's head, headTic,
// for one on such a chain, as the server left its run there, else before its entry (c44d13).
int ComputeMsWalkConfirmed(int entryTic, int headTic, bool bChain);

// [Kaori-Chani] The server tic a record's chain head was entered on, its entry less the tics the
// chain takes from the head to the record's state (c44d7).
int ComputeMsDepartureTic(int entryTic, int chainTics);

// [Kaori-Chani] The game tic of the newest record, of a history given newest first, that showed an
// actor off a death's chain, SNAP_MS_NORUN where none did (c44d11).
int ComputeMsElsewhereTic(const bool* bElsewhere, const int* gameTics, unsigned int count);

// [Kaori-Chani] The tics a jump cuts its chain head's stay of headTics by, so it departs no earlier
// than floorTic, leaving the head a tic, as P_ExplodeMissile cuts the server's (c44d11).
int ComputeMsDepartureCut(int departure, int floorTic, int headTics);

// [Kaori-Chani] The tic a death's head departs no earlier than: the tic the server told it entered
// the head on, where it told one, else the floor its records give (c44d15).
int ComputeMsToldFloor(int floorTic, bool bTold, int toldTic);

// [Kaori-Chani] The tics a new mirror replays from its actor's spawn before its frame's advance,
// those past the frame's, none past `most` or for a ring not fresh (c44d7).
int ComputeMsSpawnReplay(bool fresh, int spawnAgeTics, int frameTics,
	int most = SNAP_MS_CATCHUP);

// [Kaori-Chani] The tics a new mirror's walk stands behind its first record, its spawn state's: how
// much later than told it would leave that, none past `most` or unless fresh.
int ComputeMsFirstLate(bool fresh, int mirrorLeaves, int toldLeaves,
	int most = SNAP_MS_CATCHUP);

// [Kaori-Chani] Whether a spawn replay's steps can be placed where the mirror was on their tics: a
// missile still moving, back along its velocity, as no other's places are known (c44d12).
bool ComputeMsReplayPlaced(bool bMissile, bool bMoving);

// [Kaori-Chani] Whether a new mirror's first record, read as seeded, runs its state: entered within
// SNAP_MS_SLACK tics on the seed's own tic.
// [MGOOOOOO] Not one the actor's first tic entered, whose actions ComputeLeadIn answers for.
bool ComputeMsSeedRuns(bool fresh, bool seededThisTic, int ageTics, bool bFirstTic);

// [MGOOOOOO] What a new mirror knows of its actor's first tic, which passes the spawn's zero-tic states and runs their actions.
struct SnapLeadInFacts
{
	bool	bSeen;			// an earlier mirror of this same actor answered for it
	bool	bCopyTicked;	// its legacy copy ran it, shown until this mirror came
	bool	bLands;			// the record's state is on the run that tic began
	bool	bNamed;			// and is the very state it ended in
	bool	bLaps;			// which its run is back in every tic
	bool	bSpawn;			// or its spawn state, which only a lap enters after its spawn
	bool	bMoves;
	int		newestTic;		// the newest game tic told, a tic past the last the server ran
	int		spawnAge;		// the tics since its spawn, 0 for one older than a server tells
	int		entryTic;		// the server tic it entered the record's state on
};

// [MGOOOOOO] Whether the mirror runs that tic's spawners, on which server tic and how many tics ago, and the last tic an entry of that first tic's bears (SNAP_MS_NORUN for none).
struct SnapLeadIn
{
	bool			bRuns;
	int				tic;
	unsigned int	owed;
	int				lastEntry;
};

// [MGOOOOOO] Once for each actor: on its spawn's tic, or the next where the record entered that tic's last state then and it was no lap, and now for a still one older than the window, as a joiner's legacy copy does.
SnapLeadIn ComputeLeadIn(const SnapLeadInFacts &facts, int window);

// [Kaori-Chani] Whether a record read as seeded is a projectile's hit, a jump: it names a death
// chain the mirror isn't in yet, entered within SNAP_MS_SLACK tics for a new ring, which may only
// now see a long dead one, or after a gap within a head's horizon, as the mirror stood alive.
// [Kaori-Chani] That long too for a new one's that began with the client there (`bHere`), its
// enter late, as in a burst.
bool ComputeMsSeedDies(bool bNamesChain, bool bInChain, int ageTics, bool bFresh, bool bHere);
// [Kaori-Chani] Whether what a new mirror's actor entered on `tic` can't have run here: since the
// first snapshot, by no earlier mirror of it (`bAgain`), nor by a detour run on `detourTic`.
bool ComputeMsBeganHere(int tic, int firstTic, bool bAgain, bool bDetour, int detourTic);

// [Kaori-Chani] One state of a death entry's walk to a record's named state: it lands there, passes
// on as a zero-tic state, or ends the walk as a timed state or past the step limit.
enum SnapMsEntryStep { SNAP_MS_STEP_LANDS, SNAP_MS_STEP_PASSES, SNAP_MS_STEP_OFF };

// [Kaori-Chani] The most zero-tic states a death entry's walk passes, as the dead-end test's guard.
static const int SNAP_MS_ENTRY_STEPS = 64;

// [Kaori-Chani] The walk's verdict on its step-th state, the named one or not, by its duration.
// [Doruk-Aksoy] timed is FState::IsTimed, a fraction of a tic counting as a stay.
SnapMsEntryStep ComputeMsEntryStep(bool named, bool timed, int step);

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

// [Doruk-Aksoy] How far ComputeMirrorAgrees walks either state's chain to find the other.
#define SNAP_AGREE_WALK		8

// [Doruk-Aksoy] Whether a mirror on a record's frame already tracks it: either state reaches the other within SNAP_AGREE_WALK, and the mirror is not resting at zero tics, where Spawn() leaves a zero-tic first frame that the advance never leaves.
template <typename State, typename Next>
inline bool ComputeMirrorAgrees(bool sameFrame, State mirror, int mirrorTics, State wire, Next next)
{
	if ((sameFrame == false) || (mirrorTics == 0))
		return false;
	if ((wire == State()) || (mirror == wire))
		return true;
	for (int dir = 0; dir < 2; ++dir)
	{
		State p = (dir == 0) ? mirror : wire;
		const State want = (dir == 0) ? wire : mirror;
		for (unsigned int k = 0; (k < SNAP_AGREE_WALK) && (p != State()); ++k)
		{
			p = next(p);
			if (p == want)
				return true;
		}
	}
	return false;
}

}} // namespace zx::netsnapshot

//*****************************************************************************
//	PSPRITE RECORDS

// [Kaori-Chani] The most tics a layer is carried at once, after missing frames or to its record.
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

// [Kaori-Chani] The state `from`'s chain comes to rest in, itself where it is timed, or none where
// the chain ends or the step limit comes first.
template <typename State, typename Next, typename Tics>
inline State ComputePsprLanding(State from, Next next, Tics tics)
{
	State p = from;
	for (int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (p != State()); ++n)
	{
		if (tics(p) != 0)
			return p;
		p = next(p);
	}
	return State();
}

// [Kaori-Chani] The tics a layer's state takes under sv_fastweapons, as P_SetPsprite gives them: at
// 2 the weapon's stay a tic with an action and none without, else each takes one.
inline int ComputePsprStay(int tics, bool bAction, bool bWeapon, int fast)
{
	if ((fast >= 2) && bWeapon)
		return bAction ? 1 : 0;
	return (fast != 0) ? 1 : tics;
}

// [Kaori-Chani] The thinks those tics last, two to a think at double firing speed, none where the
// state is held for good.
inline int ComputePsprLeft(int tics, bool bDouble)
{
	return (tics < 0) ? 0 : (bDouble ? (tics + 1) / 2 : tics);
}

// [Kaori-Chani] The entries told in six bits that a layer hasn't made, none where it is ahead.
inline int ComputeEntriesMissed(unsigned int told, unsigned int made)
{
	const int past = (int)((told - made) & 63u);
	return (past < 32) ? past : 0;
}

// [Kaori-Chani] Whether a jump's number, a byte that wraps, is `upTo` or one before it.
inline bool ComputeJumpWithin(unsigned int number, unsigned int upTo)
{
	return ((upTo - number) & 255u) < 128u;
}

// [Kaori-Chani] Whether a layer stays on a state by itself: none, one held for good, or one whose
// default chain comes back to it, as Ready's does.
template <typename State, typename Next, typename Tics>
inline bool ComputePsprLoops(State state, Next next, Tics tics)
{
	return (state == State()) || (tics(state) < 0)
		|| (ComputePsprLanding(next(state), next, tics) == state);
}

// [Kaori-Chani] The tics a player didn't think in since its last think, a tic whose zero is none.
inline int ComputePsprStood(int tic, int lastThink)
{
	return ((lastThink != 0) && (tic > lastThink + 1)) ? tic - lastThink - 1 : 0;
}

// [Kaori-Chani] Whether a record on a layer's own state says it was entered again: it runs out
// `recDue`, at least half the state's `tics` past the entry the layer knows, on `due`.
inline bool ComputePsprReentered(int due, int recDue, int tics)
{
	return (tics > 0) && (2 * (recDue - due) >= tics);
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

// [Kaori-Chani] Whether `rec` is on the default chain from `from`.
template <typename State, typename Next>
inline bool ComputePsprOnChain(State from, State rec, Next next)
{
	State p = from;
	for (int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (p != State()); ++n)
	{
		if (p == rec)
			return true;
		p = next(p);
	}
	return false;
}

// [Kaori-Chani] Whether a record ends a raise here, its Ready entry then to run as A_Raise runs it:
// on Ready's chain, or off it by a jump and not a shot, on Select's or yet to come to Ready.
template <typename State, typename Next, typename Moves>
inline bool ComputePsprRaised(bool bRaising, bool bFires, State ready, State select, State rec,
	Next next, Moves moves)
{
	if (bRaising == false)
		return false;
	if (ComputePsprOnChain(ready, rec, next))
		return true;
	if (bFires || ComputePsprOnChain(select, rec, next))
		return false;
	State p = rec;
	for (int n = 0; (n < SNAP_MS_ENTRY_STEPS) && (p != State()); ++n)
	{
		if ((p == ready) || moves(p))
			return false;
		p = next(p);
	}
	return true;
}

// [Kaori-Chani] Whether a record has a weapon up, its raise over: on a shot, or past the raise as
// above, and for a state this client can't name, which no raise may wait on.
template <typename State, typename Next, typename Moves>
inline bool ComputePsprUp(bool bFires, State ready, State select, State rec, Next next,
	Moves moves)
{
	return (rec == State()) || bFires
		|| ComputePsprRaised(true, false, ready, select, rec, next, moves);
}

// [Kaori-Chani] Whether a raise at its top waits there: records come for the weapon, and none
// settled yet has it up, so Ready's entry is still to run, by the one that does.
inline bool ComputeRaiseWaits(bool bRecords, bool bHeld, bool bUp)
{
	return bRecords && bHeld && (bUp == false);
}

// [Kaori-Chani] Whether a waiting record is from before the switch whose weapon now comes up: of
// the one put away, or captured by the tic it was told, but none of the new one.
inline bool ComputePsprStale(bool bUp, bool bAway, int tic, int toldTic)
{
	return (bUp == false) && (bAway || (tic <= toldTic));
}

// [Kaori-Chani] Whether a shot told now is the weapon's a switch told of, not the newest record's:
// that one idle, so with no shot to come, and in hand since before the switch was told.
inline bool ComputeShotIsTold(bool bIdle, int classTic, int toldTic)
{
	return bIdle && (classTic <= toldTic);
}

// [Kaori-Chani] Whether a layer whose state runs out waits for its record: not on a loop of its
// own, nor on a raise started here that no record has met.
inline bool ComputePsprWaits(bool bLoops, bool bRaising, bool bSettled)
{
	return (bLoops == false) && (bSettled || (bRaising == false));
}

// [Kaori-Chani] Whether a record's entry runs its spawners on a layer that can't follow it: Ready's
// run as the weapon is brought up, so not before it is held.
inline bool ComputePsprEntryRuns(bool bReady, bool bHeld)
{
	return (bReady == false) || bHeld;
}

// [Doruk-Aksoy] Whether a record brings up the weapon a switch told of while the last one still lowers here: not one from before that weapon was put away, older than the newest records in a row with it.
inline bool ComputePsprBringsUp(bool bHeld, bool bPending, bool bTold, int tic, int classTic)
{
	return (bHeld == false) && bPending && bTold && (tic >= classTic);
}

//*****************************************************************************
//	THE APPEARANCE WALK

// [Kaori-Chani] What a walk crossed or stopped on, and its step bound.
#define SNAP_WALK_RNG		1	// crossed a state whose duration is random
#define SNAP_WALK_SUBTIC	2	// [Doruk-Aksoy] crossed a state with a fraction of a tic (ops.Frac), which only the carry times
#define SNAP_WALK_HELD		4	// stopped on a state it can never leave
#define SNAP_WALK_CAPPED	8	// hit the step bound; the result is not a landing
static const int SNAP_WALK_MAX_STEPS = 64;	// chains are cyclic; zero-tic states free-run

// [Kaori-Chani] A state's tics as SetState gives them where the skill scales its Fast or Slow
// (AActor::GetTics): Fast halved, rounding up, else Slow doubled.
int ComputeWalkTics(int tics, bool bFastState, bool bSlowState, bool bFast, bool bSlow);

// [Kaori-Chani] Whether an actor's Fast states walk scaled, as AActor::isFast reads its flags5:
// ALWAYSFAST first, then NEVERFAST, else the skill's.
bool ComputeWalkFast(bool bAlwaysFast, bool bNeverFast, bool bSkillFast);

// [Kaori-Chani] A mirror's advance this frame: the tics since its last, whole up to 64, else none.
int ComputeAnimCatchUp(int sinceTics);

// [Kaori-Chani] Those it walks with no effects instead: all of them where they are over 64 (A13).
// None for a tic over half the word off, another stream's (ComputeWalkSince).
int ComputePastTics(int sinceTics);

// [Kaori-Chani] Whether the rotor skips a FAR mirror this frame: off its phase, while it is under 2
// tics or under 2 frames since its last advance, the whole off tic at high rates. Not one owed more
// than 8 tics, which would stand that far behind for a frame more.
bool ComputeFarSkips(bool bOffPhase, int sinceTics, int framesSince);

// [Kaori-Chani] What the rotor's earlier test reads of a mirror as last drawn, its distances from
// there squared in map units, selfDistSq -1 with collision off.
struct SnapFarEarly
{
	bool bStanding, bPlayer, bFar, bProbe, bSolid;
	long long camDistSq, farIn, selfDistSq, collideOut;
	bool bOffPhase;
	int sinceTics, framesSince;
};

// [Kaori-Chani] Whether the rotor skips a FAR mirror before its sample: one ComputeFarSkips skips,
// which the passes the sample feeds would leave FAR and unsolid, not a player's nor probed.
bool ComputeFarSkipsEarly(const SnapFarEarly& f);

// [Kaori-Chani] Whether a GhostFrame pass has nothing new: a full run before it at its gametic, the
// ghost-input stamp unchanged since.
bool ComputeGhostNothingNew(bool bRan, int runTic, int tic, unsigned int runStamp,
	unsigned int stamp);

// [Kaori-Chani] Whether a GhostFrame pass visits only what changed: at its last run's gametic, with
// no reset or map change since, the pass on, no recording, and a camera that is no mirror and the
// same as that run's.
bool ComputeGhostPartial(bool bSameTic, bool bFullDue, bool bFullPass, bool bRecording,
	bool bCamera);

// [Kaori-Chani] Whether a visited mirror's animation advances this run: on a new tic, for a new
// record, event or mirror, for tics it held (A14), or on every run under fua_csnap_packetanim.
bool ComputeAnimDue(bool bSameTic, bool bRecord, bool bHeld, bool bCreated, bool bEveryRun);

// [Kaori-Chani] The parts of a mirror fua_csnap_passcheck found drawn otherwise, one round only
// for a mirror just one of the two rounds has.
enum
{
	SNAP_CHECK_POSE = 1, SNAP_CHECK_ANCHOR = 2, SNAP_CHECK_STATE = 4, SNAP_CHECK_SPRITE = 8,
	SNAP_CHECK_FRAME = 16, SNAP_CHECK_ALPHA = 32, SNAP_CHECK_ONEROUND = 64,
	SNAP_CHECK_LOOKS = SNAP_CHECK_STATE | SNAP_CHECK_SPRITE | SNAP_CHECK_FRAME | SNAP_CHECK_ALPHA
};
// [Kaori-Chani] Why a packet pass visited a mirror, any of them at once.
enum
{
	SNAP_VISIT_TOUCHED = 1, SNAP_VISIT_DRIFTING = 2, SNAP_VISIT_REMADE = 4, SNAP_VISIT_HELD = 8
};

// [Kaori-Chani] The first mirror drawn otherwise as the packet passes line tells it after its
// class: its parts, its visit (why < 0 for none), its tier and whether the full round set a record.
void ComputePassCheckText(unsigned int parts, int why, int tier, bool bRecord, char * out,
	unsigned int size);

// [Kaori-Chani] Whether a tic fill's visit finds a mirror resting: nothing new, not drifting,
// standing where it stood, and no frame change due in the tics it advances, for ghost/tic_idle.
bool ComputeTicIdle(bool bRecord, bool bDrifting, bool bStill, bool bCreated, bool bLocalAnim,
	int stateTics, int animTics);

// [Kaori-Chani] Whether a check's difference is held tics the full round paid a frame early: the
// state alone, paid and held after making them up, any held after within clockPast and no record.
bool ComputeCheckHeldPaid(unsigned int parts, unsigned int heldTics, unsigned int heldAfter,
	unsigned int paidTics, int clockPast, bool bRecord);

// [Kaori-Chani] What a mirror owes after a record set moved its walk's clock: the mirror clock's
// tics past the walk's and no more than it owed before the set, negative where the walk is past.
int ComputeSetOwed(int owedBefore, int clock, int walkClock);

// [Kaori-Chani] The tics from a mirror's walk, kept as a tic's low 16 bits, to the mirrors' clock,
// negative for one a record set past it, by no more than the clock ever catches up.
int ComputeWalkSince(int clock, unsigned int walkTic);

// [Kaori-Chani] The tic mirrors advance to this frame: the client's tics on, held 1 behind to 4
// past the newest server tic told, caught up at once.
int ComputeMirrorClock(int clock, int ticsSince, int newestTic);

// [Kaori-Chani] A new mirror's tics in the state the wire names: the wire's remaining less their
// age, at least 1, as +RANDOMIZE cuts a missile's first state on the server; else the class's.
int ComputeNewMirrorTics(int classTics, int wireTics, int ageTics);

// [Kaori-Chani] The server tic a record's state ends on: its entry tic plus the tics it told, or a
// told 255's longest stay where stateTics gives one; -1 where it never ends or nothing says.
int ComputeRecordLeaves(int entryTic, int wireTics, int stateTics);

// [Kaori-Chani] Whether a record a mirror agrees with by frame still sets it: where the mirror's
// walk leaves the record's state over a tic from when the record's does, both known.
bool ComputeAgreedRecordSets(int mirrorLeaves, int recordLeaves);

// [Kaori-Chani] Whether a record that agrees with a mirror by frame alone sets one made this visit
// (bNew) and still in its spawn state, as its walk doesn't come to the record's in time. One that
// left it, in a replay or before, may be past an old record.
bool ComputeNewMirrorSets(bool bNew, bool bInSpawn, bool bOnState, int mirrorLeaves);

// [Kaori-Chani] Whether a stale wire's state ended by the mirror's clock, or ends within
// SNAP_MS_SLACK tics of it with the mirror in its own state from no earlier than as long before, as
// one that far ahead walked there; `entered` is INT_MIN where that tic isn't known.
bool ComputeWireEnded(int recordLeaves, int clock, int entered);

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
			if (ops.Frac(from) != 0)
				flags |= SNAP_WALK_SUBTIC;
			const int tics = ComputeWalkTics(ops.Tics(from), ops.Fast(from), ops.Slow(from),
				bFast, bSlow);
			remaining = (tics < 0) ? -1 : tics;
		}
	}
	if (steps >= SNAP_WALK_MAX_STEPS)
		flags |= SNAP_WALK_CAPPED;
	return from;
}

// [Kaori-Chani] Whether the chain from `from`, ticsLeft in it, enters `to` within budget tics, a
// held or ending state only where it is `to`, and one ops.Lands says reaches it reaching it.
template <typename State, typename Ops>
inline bool ComputeMsReaches(State from, int ticsLeft, State to, int budget, const Ops & ops)
{
	if ((from == State()) || (ticsLeft < 0))
		return false;
	int spent = ticsLeft;
	State p = from;
	for (unsigned int n = 0; n < 64; ++n)
	{
		if (spent > budget)
			return false;
		p = ops.Next(p);
		if ((p == State()) || (ops.Tics(p) < 0))
			return (p == to) && (p != State());
		if ((p == to) || ops.Lands(p, to))
			return true;
		spent += ops.Tics(p);
	}
	return false;
}

// [Doruk-Aksoy] Whether A_Die can kill an actor, as P_DamageMobj returns before DMG_FORCED for one neither shootable nor vulnerable, already dead, or spectral (A_Die passes no inflictor).
inline bool ComputeMsCouldDie(bool shootable, bool vulnerable, int health, bool spectral)
{
	return (shootable || vulnerable) && (health > 0) && !spectral;
}

// [Doruk-Aksoy] Whether a mirror leaving cur for next walks past a death only the server runs (ops.Dies): cur's own, or a zero-tic one in next's chain that SetState would pass.
template <typename State, typename Ops>
inline bool ComputeMsDiesBefore(State cur, State next, const Ops & ops)
{
	if ((cur != State()) && ops.Dies(cur))
		return true;
	State p = next;
	for (unsigned int n = 0; (n < 64) && (p != State()); ++n, p = ops.Next(p))
	{
		if (ops.Timed(p))
			return false;
		if (ops.Dies(p))
			return true;
	}
	return false;
}

// [Doruk-Aksoy] The jump targets a branching reach follows at one synced draw, and the draws deep it follows them.
static const int SNAP_MS_BRANCH_TARGETS = 8;
static const int SNAP_MS_BRANCH_DEPTH = 2;

// [Doruk-Aksoy] Whether p, entered spent tics in, leads to `to` within budget, each synced draw's targets (ops.Targets) entered on its tic, steps shared under 64.
template <typename State, typename Ops>
inline bool ComputeMsBranchWalk(State p, int spent, State to, int budget, const Ops & ops, int depth, int & steps)
{
	for (; steps < 64; ++steps)
	{
		if ((p == State()) || (spent > budget))
			return false;
		if (p == to)
			return true;
		State targets[SNAP_MS_BRANCH_TARGETS];
		const int n = (depth > 0) ? ops.Targets(p, targets, SNAP_MS_BRANCH_TARGETS) : 0;
		for (int k = 0; k < n; ++k)
			if (ComputeMsBranchWalk(targets[k], spent, to, budget, ops, depth - 1, ++steps))
				return true;
		if (ops.Tics(p) < 0)
			return false;
		spent += ops.Tics(p);
		p = ops.Next(p);
	}
	return false;
}

// [Doruk-Aksoy] ComputeMsReaches through the states a synced draw on the way may jump to, which a mirror that drew as the server did walks on from.
template <typename State, typename Ops>
inline bool ComputeMsReachesBranching(State from, int ticsLeft, State to, int budget, const Ops & ops)
{
	if ((from == State()) || (ticsLeft < 0))
		return false;
	int steps = 0;
	return ComputeMsBranchWalk(ops.Next(from), ticsLeft, to, budget, ops, SNAP_MS_BRANCH_DEPTH, steps);
}

// [Kaori-Chani] Whether a mirror in `at` since `entered` walked on past a stale wire's state, as
// the server derives, so takes no hard set: that ended (ComputeWireEnded), and its chain or a
// synced draw reaches `at` by then and the slack.
template <typename State, typename Ops>
inline bool ComputeMsWalkedOn(State wire, State at, int recordLeaves, int clock, int entered,
	const Ops & ops)
{
	return ComputeWireEnded(recordLeaves, clock, entered)
		&& ComputeMsReachesBranching(wire, 0, at, clock - recordLeaves + SNAP_MS_SLACK, ops);
}

// [MGOOOOOO] The states from p on to `to` within budget tics, by the chain or a synced draw's targets depth draws deep, written to pOut from its nth on: how many it then holds, `to` left out, or -1 where no way of at most max states leads there.
template <typename State, typename Ops>
inline int ComputeMsPath(State p, int spent, State to, int budget, const Ops & ops, int depth, int & steps, State * pOut, bool * pJumped, int n, int max)
{
	for (; steps < 64; ++steps)
	{
		if (p == to)
			return n;
		if ((p == State()) || (n >= max))
			return -1;
		pOut[n] = p;
		pJumped[n++] = true;
		State targets[SNAP_MS_BRANCH_TARGETS];
		const int draws = (depth > 0) ? ops.Targets(p, targets, SNAP_MS_BRANCH_TARGETS) : 0;
		for (int k = 0; k < draws; ++k)
		{
			const int found = ComputeMsPath(targets[k], spent, to, budget, ops, depth - 1, ++steps, pOut, pJumped, n, max);
			if (found >= 0)
				return found;
		}
		pJumped[n - 1] = false;
		spent += ops.Tics(p);
		if ((ops.Tics(p) < 0) || (spent > budget))
			return -1;
		p = ops.Next(p);
	}
	return -1;
}

// [MGOOOOOO] ComputeMsFirstStay's answer for a state that never ends, over any other's and under finding none.
static const int SNAP_MS_FOREVER = 0x7ffffffe;

// [MGOOOOOO] The fewest tics the first timed state a run from p comes to stays, down its zero-tic chain and each synced draw's targets on it, and `least` where none stays shorter.
template <typename State, typename Ops>
inline int ComputeMsFirstStay(State p, int least, const Ops & ops, int depth, int & steps)
{
	for (; (steps < 64) && (p != State()); ++steps, p = ops.Next(p))
	{
		if (ops.Timed(p))
		{
			const int stay = (ops.Tics(p) < 0) ? SNAP_MS_FOREVER : ops.Tics(p);
			return (stay < least) ? stay : least;
		}
		State targets[SNAP_MS_BRANCH_TARGETS];
		const int n = (depth > 0) ? ops.Targets(p, targets, SNAP_MS_BRANCH_TARGETS) : 0;
		for (int k = 0; k < n; ++k)
			least = ComputeMsFirstStay(targets[k], least, ops, depth - 1, ++steps);
	}
	return least;
}

// [Kaori-Chani] The frames one way through a tic can pass, the states a frame on it can name, and
// the frames looked at before the ways are given up on.
static const int SNAP_MS_WAY = 64;
static const int SNAP_MS_WAY_TARGETS = 16;
static const int SNAP_MS_WAY_STEPS = 1024;

// [Kaori-Chani] The most states a frame's own ways on are followed through before they are unsure.
static const int SNAP_MS_LEFT_REACH = 256;

// [Kaori-Chani] The frames from `from` to `to` by the default chain that act (ops.Acts) and that an
// actor in `to` can't come back to, in order, `to` itself last where it can't enter that again;
// none for a frame a jump on the way may have skipped, nor where `to` is off the chain.
template <typename State, typename Ops>
inline int ComputeMsLeftForGood(State from, State to, const Ops & ops, State * pOut)
{
	State path[SNAP_MS_WAY];
	State targets[SNAP_MS_WAY_TARGETS];
	int n = 0;
	bool bActs = false;
	for (State p = from; ; p = ops.Next(p))
	{
		if ((p == State()) || (n >= SNAP_MS_WAY))
			return 0;
		path[n++] = p;
		bActs = bActs || ops.Acts(p);
		if (p == to)
			break;
	}
	if (bActs == false)
		return 0;
	// [Kaori-Chani] Every state `to` leads to, `to` among them only by a way back to it.
	State seen[SNAP_MS_LEFT_REACH];
	int nSeen = 0;
	State at = to;
	for (int i = 0; ; ++i)
	{
		const int jumps = ops.Targets(at, targets, SNAP_MS_WAY_TARGETS);
		for (int k = -1; k < jumps; ++k)
		{
			const State on = (k < 0) ? ops.Next(at) : targets[k];
			int j = 0;
			while ((j < nSeen) && (seen[j] != on))
				++j;
			if ((on == State()) || (j < nSeen))
				continue;
			if (nSeen >= SNAP_MS_LEFT_REACH)
				return 0;
			seen[nSeen++] = on;
		}
		if (i >= nSeen)
			break;
		at = seen[i];
	}
	// [Kaori-Chani] A jump that comes back further down may have skipped those between.
	bool unsure[SNAP_MS_WAY] = {};
	for (int i = 0; i + 1 < n; ++i)
	{
		const int jumps = ops.Targets(path[i], targets, SNAP_MS_WAY_TARGETS);
		for (int k = 0; k < jumps; ++k)
		{
			State p = targets[k];
			int j = n;
			for (int s = 0; (s < SNAP_MS_WAY) && (p != State()) && (j == n); ++s, p = ops.Next(p))
				for (j = 0; (j < n) && (path[j] != p); )
					++j;
			for (int u = i + 1; (j < n) && (u < j); ++u)
				unsure[u] = true;
		}
	}
	int left = 0;
	for (int i = 0; i < n; ++i)
	{
		int j = 0;
		while ((j < nSeen) && (seen[j] != path[i]))
			++j;
		if ((j == nSeen) && (unsure[i] == false) && ops.Acts(path[i]))
			pOut[left++] = path[i];
	}
	return left;
}
// [Kaori-Chani] The ways a server can have gone in one tic: how many, whether any took a jump, and
// the frames every one of them ran, in their order.
template <typename State>
struct SnapMsWays
{
	State	shared[SNAP_MS_WAY];
	int		n;
	int		ways;
	bool	bJumps;
	bool	bLost;		// [Kaori-Chani] given up on, too long or too many
};

// [Kaori-Chani] ComputeMsWays' walk of every way on from a state, `way` the frames it has passed.
template <typename State, typename Ops>
struct SnapMsWayWalk
{
	const Ops&			ops;
	const State			to;
	const State			told;
	const bool			bDraws;
	int					steps;
	State				way[SNAP_MS_WAY];
	SnapMsWays<State>&	out;

	bool Has(const State* frames, int n, State p) const
	{
		for (int k = 0; k < n; ++k)
			if (frames[k] == p)
				return true;
		return false;
	}

	// [Kaori-Chani] A way that got there: the first one's frames, then only those each other has.
	void Take(int n, bool bJumped)
	{
		out.bJumps = out.bJumps || bJumped;
		const int had = (out.ways++ == 0) ? n : out.n;
		const State* const from = (out.ways == 1) ? way : out.shared;
		out.n = 0;
		for (int k = 0; k < had; ++k)
			if (Has(way, n, from[k]))
				out.shared[out.n++] = from[k];
	}

	void Walk(State p, State head, int n, bool bJumped, int call)
	{
		for (; p != State(); p = ops.Next(p))
		{
			if (p == to)
			{
				if ((told == State()) || (head == told))
					Take(n, bJumped);
				return;
			}
			// [Kaori-Chani] A frame met again is a loop in the tic, which SetState never leaves.
			if (Has(way, n, p))
				return;
			if ((n >= SNAP_MS_WAY) || (--steps < 0))
			{
				out.bLost = true;
				return;
			}
			way[n++] = p;
			State targets[SNAP_MS_WAY_TARGETS];
			targets[0] = State();
			const bool bDrawn = bDraws && ops.Draw(p, call, targets[0]);
			const int named = bDrawn ? 1 : ops.Targets(p, targets, SNAP_MS_WAY_TARGETS);
			for (int k = 0; k < named; ++k)
				if (targets[k] != State())
					Walk(targets[k], ops.Follows(p, targets[k]) ? head : targets[k], n, true, call);
			if ((bDrawn && (targets[0] != State())) || ops.Timed(p))
				return;
		}
	}
};

// [Kaori-Chani] The ways from any of `froms` to `to` within a tic, by the chain and the jumps its
// frames name (ops.Targets), less those a synced draw rules out (ops.Draw) unless it rules out all,
// and those whose last branch isn't `told`, State() for none told; false where none is found.
template <typename State, typename Ops>
inline bool ComputeMsWays(const State* froms, int count, State to, State told, const Ops& ops,
	SnapMsWays<State>& out)
{
	for (int pass = 0; pass < 2; ++pass)
	{
		out.n = out.ways = 0;
		out.bJumps = out.bLost = false;
		SnapMsWayWalk<State, Ops> walk = { ops, to, told, pass == 0, SNAP_MS_WAY_STEPS, {}, out };
		for (int k = 0; k < count; ++k)
			walk.Walk(froms[k], froms[k], 0, false, 0);
		if (out.bLost)
			return false;
		if (out.ways > 0)
			return true;
	}
	return false;
}

// [Doruk-Aksoy] Whether the ring ran state in any of its `newest` newest entries.
template <typename State>
inline bool ComputeMsRanSince(const SnapMsRing<State> & ring, unsigned int newest,
	typename SnapMsRing<State>::Key state)
{
	for (unsigned int k = 0; k < newest; ++k)
	{
		const SnapMsEntry<State>& e = ComputeMsEntryAt(ring, k);
		if ((e.state == state) && e.ran)
			return true;
	}
	return false;
}

// [Doruk-Aksoy] The frames a jump's ways share (ComputeMsWays) from the timed state the ring left on entryTic, else those every one it left within SNAP_MS_SLACK has, wherever the mirror walked since, less the frames it ran since on that walk; headEnds is the tic the newest entry's stay ends, apart(from, to) the tics between two less any the actor was frozen, out holds SNAP_MS_WAY, and -1 is no such way.
// [MGOOOOOO] pWays, where given, takes how many ways there are, as with more than one the frames may not be all of any.
template <typename State, typename Ops, typename Apart>
inline int ComputeMsRingPath(const SnapMsRing<State> & ring, int headEnds, int entryTic,
	typename SnapMsRing<State>::Key to, typename SnapMsRing<State>::Key told, const Ops & ops,
	const Apart & apart, State * out, int * pWays = nullptr)
{
	State fits[SNAP_MS_RING];
	int fit = 0;
	int kept = -1;
	int leaves = headEnds;
	for (unsigned int k = 0; (k < ring.count) && (apart(leaves, entryTic) <= SNAP_MS_SLACK); ++k)
	{
		const SnapMsEntry<State>& e = ComputeMsEntryAt(ring, k);
		const bool bExact = apart(leaves, entryTic) == 0;
		// [Kaori-Chani] A loop's state again, a lap before, is no second one.
		bool bNear = (leaves <= entryTic + SNAP_MS_SLACK) && ops.Timed(e.state);
		for (int i = 0; (i < fit) && bNear && (bExact == false); ++i)
			bNear = (fits[i] != e.state);
		leaves = e.clock;
		SnapMsWays<State> ways;
		const State from = ops.Next(e.state);
		if ((bNear == false) || (ComputeMsWays<State>(&from, 1, to, told, ops, ways) == false)
			|| (ways.bJumps == false))
			continue;
		State own[SNAP_MS_WAY];
		int n = 0;
		for (int i = 0; i < ways.n; ++i)
			if (ComputeMsRanSince(ring, k, ways.shared[i]) == false)
				own[n++] = ways.shared[i];
		// [Kaori-Chani] The first that fits gives its frames, another leaves those it has too.
		const bool bAll = bExact || (fit == 0);
		const int had = bAll ? n : kept;
		kept = 0;
		for (int i = 0; i < had; ++i)
		{
			const State p = bAll ? own[i] : out[i];
			bool bHas = bAll;
			for (int j = 0; (j < n) && (bHas == false); ++j)
				bHas = (own[j] == p);
			if (bHas)
				out[kept++] = p;
		}
		const bool bSame = (ways.ways == 1) && (kept == had) && (kept == n);
		if ((pWays != nullptr) && (bAll || (bSame == false)))
			*pWays = bAll ? ways.ways : 2;
		if (bExact)
			return kept;
		fits[fit++] = e.state;
	}
	return kept;
}

// [Doruk-Aksoy] The states the jumps a ring's walk came to name, newest first and each once: the frames a loop's pass may have begun at when a record told only a later one; ops as ComputeMsWays', the count returned, at most max.
template <typename State, typename Ops>
inline int ComputeMsLoopHeads(const SnapMsRing<State> & ring, const Ops & ops, State * out, int max)
{
	int n = 0;
	for (unsigned int k = 0; k < ring.count; ++k)
	{
		const State from = ComputeMsEntryAt(ring, k).state;
		if (ops.Timed(from) == false)
			continue;
		State p = ops.Next(from);
		for (int steps = 0; (steps < SNAP_MS_WAY) && (p != State()); ++steps, p = ops.Next(p))
		{
			State targets[SNAP_MS_WAY_TARGETS];
			const int named = ops.Targets(p, targets, SNAP_MS_WAY_TARGETS);
			for (int t = 0; t < named; ++t)
			{
				bool bHas = (targets[t] == State());
				for (int i = 0; (i < n) && (bHas == false); ++i)
					bHas = (out[i] == targets[t]);
				if (bHas)
					continue;
				if (n >= max)
					return n;
				out[n++] = targets[t];
			}
			if (ops.Timed(p))
				break;
		}
	}
	return n;
}

// [Kaori-Chani] Whether a record's frames run where the path was on their tic: a missile's only
// once it stopped, as a flying one's are run back along its speed.
bool ComputeMsSetOnPath(bool missile, bool stopped);

// [Kaori-Chani] A timed state a loop went through, and the tic it was entered on.
template <typename State>
struct SnapMsStop
{
	State	state;
	int		tic;
};

// [Kaori-Chani] ComputeMsLaps' walk of every timed way on, `way` the stops it has made.
template <typename State, typename Ops>
struct SnapMsLapWalk
{
	const State			to;
	const int			entryTic;
	int					steps;
	int					found;		// [Kaori-Chani] the ways there, 2 for any more
	int					n;
	SnapMsStop<State>	way[SNAP_MS_RING];
	SnapMsStop<State>*	out;

	// [Kaori-Chani] A way that got there, the same stops by other zero-tic frames being one.
	void Take(int made)
	{
		bool bSame = (found == 1) && (made == n);
		for (int k = 0; (k < made) && bSame; ++k)
			bSame = (way[k].state == out[k].state) && (way[k].tic == out[k].tic);
		if (bSame)
			return;
		found = (found == 0) ? 1 : 2;
		n = made;
		for (int k = 0; k < made; ++k)
			out[k] = way[k];
	}

	// [Kaori-Chani] From p on `tic`, past zero-tic frames and the jumps they name.
	void Walk(State p, Ops ops, int tic, int made, int call)
	{
		ops.tic = tic;
		for (; (p != State()) && (found < 2); p = ops.Next(p))
		{
			if (--steps < 0)
			{
				found = 2;
				return;
			}
			if ((p == to) && (tic == entryTic))
			{
				Take(made);
				return;
			}
			State targets[SNAP_MS_WAY_TARGETS];
			targets[0] = State();
			const bool bDrawn = ops.Draw(p, call, targets[0]);
			const int named = bDrawn ? 1 : ops.Targets(p, targets, SNAP_MS_WAY_TARGETS);
			for (int k = 0; k < named; ++k)
				if (targets[k] != State())
					Walk(targets[k], ops, tic, made, call);
			if (bDrawn && (targets[0] != State()))
				return;
			if (ops.Timed(p) == false)
				continue;
			const int stay = ops.Stay(p);
			if ((stay <= 0) || (tic + stay > entryTic) || (made >= (int)SNAP_MS_RING))
				return;
			way[made].state = p;
			way[made++].tic = tic;
			tic += stay;
			ops.tic = tic;
			call = 0;
		}
	}
};

// [Kaori-Chani] The timed states a loop went through since a mirror's own, `next` after it and left
// on `leaves`, before the record's `to` on entryTic; -1 where no way or several fit those tics, or
// `steps`, which one record's walks share, ran out.
template <typename State, typename Ops>
inline int ComputeMsLaps(State next, int leaves, State to, int entryTic, const Ops & ops,
	int & steps, SnapMsStop<State> * out)
{
	if ((leaves >= entryTic) || (entryTic - leaves > SNAP_MS_CATCHUP))
		return -1;
	SnapMsLapWalk<State, Ops> walk = { to, entryTic, steps, 0, 0, {}, out };
	walk.Walk(next, ops, leaves, 0, 0);
	steps = walk.steps;
	return (walk.found == 1) ? walk.n : -1;
}

// [Doruk-Aksoy] Whether a pass begun on headTic may have come to the record's frame on entryTic: a later tic, as one tic's frames are the jump path's, and no longer ago than a record walks a mirror.
bool ComputeMsLoopBegan(int headTic, int entryTic);

// [Doruk-Aksoy] The slack of ComputeMsRunOnce for a state last run on ranClock: under the tics since where its loop can come round in them (lapped), as that run was another pass's.
int ComputeMsLappedSlack(int slack, int ranClock, int clock, bool lapped);

// [Doruk-Aksoy] Whether an event lets a mirror go from a final state it walked to: its entry is no earlier than the rest, or a lap past the mirror's own entry of the state (lapped), as a timed jump frame puts the rest a tic after the pass.
bool ComputeTerminalReentry(int restTic, int entryTic, bool lapped);

// [Kaori-Chani] The tic a mirror in from, ticsLeft at clock, leaves `to` on its own walk, states
// between at their scaled tics; -1 past budget tics, an endless or random state, or the steps.
template <typename State, typename Ops>
inline int ComputeMirrorLeaves(State from, int ticsLeft, State to, int clock, int budget,
	bool bFast, bool bSlow, const Ops & ops)
{
	int at = clock;
	int left = ticsLeft;
	for (int steps = 0; steps < SNAP_WALK_MAX_STEPS; ++steps)
	{
		if (left < 0)
			return -1;
		if (from == to)
			return at + left;
		at += left;
		if (at - clock > budget)
			return -1;
		from = ops.Next(from);
		if ((from == State()) || (ops.Range(from) != 0))
			return -1;
		left = ComputeWalkTics(ops.Tics(from), ops.Fast(from), ops.Slow(from), bFast, bSlow);
	}
	return -1;
}

// [Kaori-Chani] The tics from entering `from` to entering `to` down its chain, each state's own,
// or -1 at or past `avoid`, a random or endless stay, an end or the steps (c44d7).
template <typename State, typename Ops>
inline int ComputeMsChainTics(State from, State to, State avoid, const Ops & ops)
{
	int tics = 0;
	State p = from;
	for (int steps = 0; (steps < SNAP_WALK_MAX_STEPS) && (p != State()); ++steps)
	{
		if (p == avoid)
			return -1;
		if (p == to)
			return tics;
		if ((ops.Range(p) != 0) || (ops.Tics(p) < 0))
			return -1;
		tics += ops.Tics(p);
		p = ops.Next(p);
	}
	return -1;
}

// [Kaori-Chani] The longest stay of spawn's, from tics down by at most cut and to no less than 1,
// whose walk enters `to` enterTics after the spawn's first step, else tics (c44d14).
// [Doruk-Aksoy] features/subtic: by each state's 16.16 time (ops.Raw), a state entered on the first tic its start reaches.
template <typename State, typename Ops>
inline int ComputeMsSpawnStay(State spawn, int tics, int cut, State to, int enterTics,
	const Ops & ops)
{
	const int64_t one = 65536;
	// [Doruk-Aksoy] The spawn ends on its whole stay, less what its own fraction left over; a rolled stay's time is its tics.
	const int64_t spawnRaw = ops.Raw(spawn);
	const int64_t leftOver = (int64_t)tics * one - spawnRaw;
	const int64_t spawnCarry = ((leftOver > 0) && (leftOver < one)) ? leftOver : 0;
	for (int k = tics; (k >= 1) && (k >= tics - cut); --k)
	{
		int64_t start = (int64_t)k * one - spawnCarry;
		int at = (int)((start + one - 1) >> 16) - 1;
		State p = ops.Next(spawn);
		for (int steps = 0; (steps < SNAP_WALK_MAX_STEPS) && (p != State()) && (at <= enterTics);
			++steps)
		{
			if ((p == to) && (at == enterTics))
				return k;
			if ((ops.Range(p) != 0) || (ops.Tics(p) < 0))
				break;
			start += ops.Raw(p);
			at = (int)((start + one - 1) >> 16) - 1;
			p = ops.Next(p);
		}
	}
	return tics;
}

// [MGOOOOOO] The tics a spawn state of createdTics is left after, less what a random start cut: a replay's first step leaves a zero-tic one, as the actor's own first tick did, and an endless one stays so.
inline int ComputeMsReplayTics(int createdTics, int cut = 0)
{
	return (createdTics < 0) ? createdTics : ((createdTics - cut) < 1) ? 1 : createdTics - cut;
}

// [MGOOOOOO] The tic a ring dates a NoDelay first frame's run on its actor's first tic by: a whole stay before its first lap, as that tic counted one down and a random start may have cut more.
inline int ComputeMsFirstEntry(int firstTic, int cut)
{
	return firstTic - 1 - cut;
}

// [MGOOOOOO] Whether a run entered in p is back in it on the very next tic, by its own chain, ops.Rests giving the tics each state holds the next one off.
template <typename State, typename Ops>
inline bool ComputeMsBackNextTic(State p, Ops ops)
{
	int tic = 0;
	State at = p;
	for (int k = 0; (k < SNAP_MS_ENTRY_STEPS) && (at != State()) && (ops.Range(at) == 0) && (tic <= 1); ++k)
	{
		const int rests = ops.Rests(at);
		if (rests < 0)
			return false;
		tic += rests;
		at = ops.Next(at);
		if ((at == p) && (tic == 1))
			return true;
	}
	return false;
}

}} // namespace zx::netsnapshot

//*****************************************************************************
//	KEPT LOOKS

// [MGOOOOOO] The picture an actor shows, and which of its two parts a state leaves as they were ("----" both, "####" the sprite, a '#' frame the frame).
struct StateLook
{
	unsigned short	sprite;
	unsigned char	frame;
};
struct LookKeeps
{
	bool	sprite;
	bool	frame;
};

// [MGOOOOOO] What a state keeps, from its sprite being "----" or "####" and its frame '#'.
LookKeeps ComputeLookKeeps(bool keepsBoth, bool keepsSprite, bool keepsFrame);

// [MGOOOOOO] The picture a state shows: its own, with each part it keeps taken from the picture held.
StateLook ComputeShownLook(const StateLook &own, const LookKeeps &keeps, const StateLook &held);

// [MGOOOOOO] Whether a picture is one a state that keeps its sprite or its frame shows anyway, each part it doesn't keep being its own: not a copy's or a pose's in another frame.
bool ComputeLookKept(const StateLook &own, const LookKeeps &keeps, const StateLook &shown);

// [MGOOOOOO] Whether a state leaves an actor's sprite as it was by AActor::SetState's rule for skins, once in such states: its own is the class's spawn sprite and not the empty one, on an actor without NOSKIN; a player's body has its skin told by itself.
bool ComputeSkinKept(int stateSprite, int spawnSprite, int emptySprite, bool noSkin, bool playerBody);

// [MGOOOOOO] The tics in a row, up to SNAP_KEPT_REST, that an actor has shown a picture a mirror made now would not have (`fresh`), `rested` those before this one.
unsigned char ComputeKeptRest(unsigned char rested, const StateLook &shown, const StateLook &fresh);

// [MGOOOOOO] The tics after which it is told of one, so a joiner has it within a second and nothing is sent for what soon goes.
#define SNAP_KEPT_REST	35

#endif // __SNAP_ANIM_COMPUTE_H__
