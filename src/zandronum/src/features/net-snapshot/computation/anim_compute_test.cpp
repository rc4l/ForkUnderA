// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: anim_compute_test.cpp
//
// Description: Tests for anim_compute: the mirror spawn ring's re-entry, wrap
// and window, a record's seed and a death's entry, and the loop census's
// buckets and verdicts over chains of int states.
//
//-----------------------------------------------------------------------------

#include "anim_compute.h"
#include <gtest/gtest.h>

#include <string.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A state graph for the verdicts: 1 to 5 loop (5 back to 1), 10 to 13 end at 0,
// 20 to 30 a straight chain of eleven, and 40 has no successor.
static int animtest_Next(int s)
{
	if ((s >= 1) && (s <= 4))
		return s + 1;
	if (s == 5)
		return 1;
	if ((s >= 10) && (s <= 12))
		return s + 1;
	if ((s >= 20) && (s <= 29))
		return s + 1;
	return 0;
}

// [Doruk-Aksoy] A player's run as ZDoom Wars writes it: See 50 to 53 into Spawn's zero-tic 60 and its final 61, which loops on 60; a death 70 to 72 resting at 72; and a run 80 to 81 into a rest 85 that ends in Stop.
static int animtest_RunNext(int s)
{
	if ((s >= 50) && (s <= 52))
		return s + 1;
	if (s == 53)
		return 60;
	if ((s == 60) || (s == 70) || (s == 71) || (s == 80))
		return s + 1;
	if (s == 61)
		return 60;
	if (s == 81)
		return 85;
	return 0;
}

static bool animtest_RunFinal(int s)
{
	return (s == 61) || (s == 72) || (s == 85);
}

// [Doruk-Aksoy] No state is final, a plain function so every call shares one instantiation, as CI's coverage counts.
static bool animtest_NeverFinal(int)
{
	return false;
}

// [Kaori-Chani] Fills a ring with 22 states, state s entered at tic s + 10.
static void animtest_Fill(SnapMsRing<int>& ring)
{
	memset(&ring, 0, sizeof(ring));
	ComputeMsPush(ring, 1, 10);
	ComputeMsPush(ring, 2, 11);
	ComputeMsPush(ring, 2, 12);
	for (int s = 3; s <= 22; ++s)
		ComputeMsPush(ring, s, s + 10);
}

// [Kaori-Chani] The early test reaches as far as the later verdict could after the advance: the
// age, the behind test's 8 tics, which beat the slack, and the tics the advance owes.
TEST(SnapshotAnim, TheEarlyJumpBudgetCoversTheAdvanceAndTheBehindTest)
{
	EXPECT_EQ(ComputeMsEarlyBudget(0, 0), 8);
	EXPECT_EQ(ComputeMsEarlyBudget(3, 8), 19);
	EXPECT_GE(SNAP_MS_BEHIND, SNAP_MS_SLACK);
}

// [Kaori-Chani] A missile's mirror in its flight loop as a record names Death: no seed, rest,
// resync or reach explains it, so the advance owed before it runs no flight-trail spawns.
TEST(SnapshotAnim, AnAdvanceAheadOfAJumpRunsNoSpawners)
{
	EXPECT_FALSE(ComputeMsAdvanceSpawns(true, true, false, false, false, false));
}

// [Kaori-Chani] Anything else keeps today's spawns: no record waiting, an unknown state, a ring
// just seeded, a final state resting ahead, a resync, or a state the loop reaches, as a wrap.
TEST(SnapshotAnim, AnAdvanceKeepsItsSpawnersUnlessAJumpWaits)
{
	EXPECT_TRUE(ComputeMsAdvanceSpawns(false, true, false, false, false, false));
	EXPECT_TRUE(ComputeMsAdvanceSpawns(true, false, false, false, false, false));
	EXPECT_TRUE(ComputeMsAdvanceSpawns(true, true, true, false, false, false));
	EXPECT_TRUE(ComputeMsAdvanceSpawns(true, true, false, true, false, false));
	EXPECT_TRUE(ComputeMsAdvanceSpawns(true, true, false, false, true, false));
	EXPECT_TRUE(ComputeMsAdvanceSpawns(true, true, false, false, false, true)) << "a loop's wrap";
}

// [Kaori-Chani] A fresh ring's seed is its start, not a loss: only an empty ring or a gap's
// re-seed reads as seeded to the early test.
TEST(SnapshotAnim, AFreshRingIsNotSeededToTheEarlyTest)
{
	EXPECT_FALSE(ComputeMsEarlySeeded(true, true)) << "a new mirror's, or one looping state's";
	EXPECT_TRUE(ComputeMsEarlySeeded(true, false)) << "re-seeded by a gap";
	EXPECT_FALSE(ComputeMsEarlySeeded(false, false)) << "a record has set its state";
	EXPECT_FALSE(ComputeMsEarlySeeded(false, true));
}

TEST(SnapshotAnim, AnEmptyMirrorSpawnRingNeverResyncs)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	EXPECT_FALSE(ComputeMsResync(ring, 1, -1, 0));
}

// [Kaori-Chani] A state entered again keeps one entry, at its latest tic.
TEST(SnapshotAnim, MirrorSpawnRingKeepsOneEntryPerState)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	ComputeMsPush(ring, 1, 10);
	ComputeMsPush(ring, 2, 11);
	ComputeMsPush(ring, 2, 12);
	EXPECT_EQ(2u, ring.count);
	EXPECT_EQ(2, ring.e[ring.head].state);
	EXPECT_EQ(12, ring.e[ring.head].tic);
}

// [Kaori-Chani] 22 states in all: the ring keeps the newest 16, states 7 to 22.
TEST(SnapshotAnim, MirrorSpawnRingWrapsToTheNewestEntries)
{
	SnapMsRing<int> ring;
	animtest_Fill(ring);
	EXPECT_EQ((unsigned int)SNAP_MS_RING, ring.count);
	EXPECT_EQ(22, ring.e[ring.head].state);
	EXPECT_EQ(7, ComputeMsOldest(ring).state);
	EXPECT_EQ(17, ComputeMsOldest(ring).tic);
}

// [Kaori-Chani] State 22 was entered at tic 32, the earliest a 4-tic state read at 40 may have
// been (40 - 4 - SNAP_MS_SLACK), so a 3-tic read is already too late.
TEST(SnapshotAnim, MirrorSpawnRingResyncsOnlyInsideItsWindow)
{
	SnapMsRing<int> ring;
	animtest_Fill(ring);
	EXPECT_TRUE(ComputeMsResync(ring, 22, 4, 40));
	EXPECT_FALSE(ComputeMsResync(ring, 22, 3, 40));
}

// [Kaori-Chani] An endless state resyncs however late it is read, but only if the ring still holds
// it.
TEST(SnapshotAnim, MirrorSpawnRingResyncsAnEndlessStateAtAnyAge)
{
	SnapMsRing<int> ring;
	animtest_Fill(ring);
	EXPECT_TRUE(ComputeMsResync(ring, 7, -1, 1000));
	EXPECT_FALSE(ComputeMsResync(ring, 6, -1, 1000));
}

// [Kaori-Chani] Each bucket edge's tics either side, and a negative gap, which lands in the first.
TEST(SnapshotAnim, ShadowBucketTakesItsEdges)
{
	static const struct { int gap; unsigned int want; } buckets[] =
	{
		{ -1, 0 }, { 0, 0 }, { 3, 0 }, { 4, 1 }, { 8, 1 }, { 9, 2 },
		{ 17, 2 }, { 18, 3 }, { 35, 3 }, { 36, 4 }, { 1000, 4 },
	};
	for (unsigned int i = 0; i < sizeof(buckets) / sizeof(buckets[0]); ++i)
	{
		EXPECT_EQ(buckets[i].want, ComputeShadowBucket(buckets[i].gap))
			<< "bucket at " << buckets[i].gap << " tics";
	}
}

TEST(SnapshotAnim, ShadowVerdictWalksTheStateGraph)
{
	static const struct { int shadow, wire, want; } cases[] =
	{
		{ 3, 3, SNAP_SHADOW_EXACT },
		{ 2, 4, SNAP_SHADOW_BEHIND },		// forward on the shadow's chain
		{ 20, 28, SNAP_SHADOW_BEHIND },		// 8 steps: the walk's last
		{ 20, 29, SNAP_SHADOW_OFF },		// 9 steps: past it, either way
		{ 28, 20, SNAP_SHADOW_AHEAD },		// the wire's chain reaches the shadow
		{ 4, 2, SNAP_SHADOW_BEHIND },		// a loop reaches both ways; behind is tried first
		{ 10, 3, SNAP_SHADOW_OFF },			// the shadow's chain ends at 0
		{ 40, 10, SNAP_SHADOW_OFF },		// no successor at all
		{ 13, 11, SNAP_SHADOW_AHEAD },		// from the end of a chain, only ahead
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_EQ(cases[i].want, ComputeShadowVerdict(cases[i].shadow, cases[i].wire, animtest_Next))
			<< "case " << i << ": shadow " << cases[i].shadow << ", wire " << cases[i].wire;
	}
}

TEST(SnapshotAnim, TerminalHoldLetsGoWhenTheServerWentBack)
{
	static const struct { bool rests; int rest, prev, wire; bool want; } cases[] =
	{
		{ false, 61, 52, 53, false },	// not resting ahead: nothing to hold
		{ true, 72, 0, 71, true },		// no earlier wire: held, a death's event
		{ true, 61, 70, 50, true },		// an earlier wire off the rest's chain: held
		{ true, 61, 52, 52, true },		// the same state again, a replay: held
		{ true, 61, 51, 53, true },		// forward along the run toward the rest: held
		{ true, 72, 70, 71, true },		// a death catching up with its corpse: held
		{ true, 85, 80, 81, true },		// forward toward a rest that ends in Stop: held
		{ true, 61, 53, 50, false },	// See entered again past the rest: taken
		{ true, 61, 52, 51, false },	// back up the run: taken
		{ true, 61, 61, 50, false },	// from the rest itself, which goes nowhere new: taken
		{ true, 85, 85, 80, false },	// from a rest that ends in Stop, which no walk reaches again: taken
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_EQ(cases[i].want, ComputeTerminalHold(cases[i].rests, cases[i].rest, cases[i].prev,
			cases[i].wire, animtest_RunNext, animtest_RunFinal))
			<< "case " << i << ": prev " << cases[i].prev << ", wire " << cases[i].wire;
	}
}

TEST(SnapshotAnim, TerminalHoldWalkStopsAtAChainEnd)
{
	// [Doruk-Aksoy] 70's chain reaches the rest 72 and ends at 0 before any wire past it, so the server went elsewhere.
	EXPECT_FALSE(ComputeTerminalHold(true, 72, 70, 99, animtest_RunNext, animtest_NeverFinal));
	// [Doruk-Aksoy] A loop with no final state stops at the walk's bound, as ghost_RestsAhead does.
	EXPECT_FALSE(ComputeTerminalHold(true, 3, 1, 99, animtest_Next, animtest_NeverFinal));
	// [Doruk-Aksoy] A loop that never reaches the rest stops the previous wire's walk at the same bound: held.
	EXPECT_TRUE(ComputeTerminalHold(true, 99, 1, 2, animtest_Next, animtest_NeverFinal));
}

// [Kaori-Chani] A record reads a fresh ring as seeded only on the tic it was seeded.
TEST(SnapshotAnim, ARecordReadsAFreshRingAsSeededOnlyOnItsSeedTic)
{
	EXPECT_FALSE(ComputeMsRecordSeeded(true, true, false)) << "a new mirror's, animated since";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, true, true)) << "a new mirror's first tic";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, false, false)) << "re-seeded by a gap";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, false, true));
	EXPECT_FALSE(ComputeMsRecordSeeded(false, false, true)) << "a record has set its state";
	EXPECT_FALSE(ComputeMsRecordSeeded(false, true, false));
}

// [Kaori-Chani] A death entry's walk lands on the named state, passes zero-tic states, and ends at
// a timed, held or random-duration state or past its limit.
TEST(SnapshotAnim, ADeathEntrysWalkLandsPassesOrEnds)
{
	EXPECT_EQ(SNAP_MS_STEP_LANDS, ComputeMsEntryStep(true, 350, 0, 0)) << "the entry itself";
	EXPECT_EQ(SNAP_MS_STEP_LANDS, ComputeMsEntryStep(true, 0, 0, 2));
	EXPECT_EQ(SNAP_MS_STEP_PASSES, ComputeMsEntryStep(false, 0, 0, 0));
	EXPECT_EQ(SNAP_MS_STEP_PASSES, ComputeMsEntryStep(false, 0, 0, SNAP_MS_ENTRY_STEPS - 1));
	EXPECT_EQ(SNAP_MS_STEP_OFF, ComputeMsEntryStep(false, 0, 0, SNAP_MS_ENTRY_STEPS));
	EXPECT_EQ(SNAP_MS_STEP_OFF, ComputeMsEntryStep(false, 8, 0, 1)) << "a timed state first";
	EXPECT_EQ(SNAP_MS_STEP_OFF, ComputeMsEntryStep(false, -1, 0, 1)) << "a held state first";
	EXPECT_EQ(SNAP_MS_STEP_OFF, ComputeMsEntryStep(false, 0, 2, 1)) << "zero tics by chance";
}

// [Kaori-Chani] A jump runs from the first listed entry whose walk lands, and from none without.
TEST(SnapshotAnim, AJumpRunsFromTheFirstDeathEntryThatLands)
{
	const bool deathLands[3] = { true, true, false };
	const bool crashLands[3] = { false, false, true };
	const bool none[3] = { false, false, false };
	EXPECT_EQ(0, ComputeMsDeathEntry(deathLands, 3));
	EXPECT_EQ(2, ComputeMsDeathEntry(crashLands, 3));
	EXPECT_EQ(-1, ComputeMsDeathEntry(none, 3));
	EXPECT_EQ(-1, ComputeMsDeathEntry(none, 0));
}

// [Kaori-Chani] An explosion's entry is the first whose state it is, Death's where it is that.
TEST(SnapshotAnim, AnExplosionsEntryIsTheFirstWhoseStateItTook)
{
	EXPECT_EQ(SNAPDEATH_DEATH, ComputeDeathEntry(true, true, false, false))
		<< "a Death.Extreme the class lacks finds Death";
	EXPECT_EQ(SNAPDEATH_EXTREME, ComputeDeathEntry(false, true, false, false));
	EXPECT_EQ(SNAPDEATH_CRASH, ComputeDeathEntry(false, false, true, false));
	EXPECT_EQ(SNAPDEATH_BURROWEND, ComputeDeathEntry(false, false, false, true));
	EXPECT_EQ(SNAPDEATH_DEATH, ComputeDeathEntry(false, false, false, false)) << "none of them";
	EXPECT_EQ(3, (int)SNAPDEATH_BURROWEND) << "two misc bits hold every entry";
}
