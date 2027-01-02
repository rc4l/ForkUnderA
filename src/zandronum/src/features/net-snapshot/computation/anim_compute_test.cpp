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
// [Kaori-Chani] Also a psprite layer's verdict on its record and a weapon entry's walk.
//
//-----------------------------------------------------------------------------

#include "anim_compute.h"
#include "entryage_compute.h"	// [Kaori-Chani] SNAP_HEAD_HORIZON
#include "features/subtic/computation/subtic_compute.h"	// [MGOOOOOO] ComputeFrameTics
#include <gtest/gtest.h>

#include <limits.h>
#include <string.h>
#include <vector>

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

// [Kaori-Chani] A loop's next entry of a state takes its run afresh with its server tic, while the
// same entry pushed again keeps a run it made.
TEST(SnapshotAnim, MirrorSpawnRingKeepsARunOnlyForItsOwnServerTic)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	ComputeMsPush(ring, 1, 10, 100, true);
	ComputeMsPush(ring, 1, 11, 100, false);
	EXPECT_TRUE(ring.e[ring.head].ran);
	EXPECT_EQ(11, ring.e[ring.head].tic);
	ComputeMsPush(ring, 1, 14, 104, false);
	EXPECT_FALSE(ring.e[ring.head].ran);
	EXPECT_EQ(104, ring.e[ring.head].clock);
	EXPECT_EQ(1u, ring.count);
}

// [Kaori-Chani] A resync's entry is the newest of its state inside the window, by its place.
TEST(SnapshotAnim, AResyncFindsItsNewestEntrysPlace)
{
	SnapMsRing<int> ring;
	animtest_Fill(ring);
	EXPECT_EQ(0, ComputeMsResyncAt(ring, 22, 4, 40));
	EXPECT_EQ(2, ComputeMsResyncAt(ring, 20, 4, 36));
	EXPECT_EQ(-1, ComputeMsResyncAt(ring, 22, 3, 40));
}

// [Kaori-Chani] A record of a lap the mirror has gone past is that lap's entry, by its tic alone.
TEST(SnapshotAnim, ARecordsOwnLapIsTheEntryOnItsTic)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	EXPECT_EQ(-1, ComputeMsEntryOn(ring, 1, 100)) << "an empty ring";
	ComputeMsPush(ring, 1, 10, 100, true);
	ComputeMsPush(ring, 2, 11, 101, true);
	ComputeMsPush(ring, 1, 12, 102, true);
	EXPECT_EQ(0, ComputeMsEntryOn(ring, 1, 102));
	EXPECT_EQ(2, ComputeMsEntryOn(ring, 1, 100)) << "a lap before the newest";
	EXPECT_EQ(-1, ComputeMsEntryOn(ring, 1, 101)) << "another state's tic";
	EXPECT_EQ(-1, ComputeMsEntryOn(ring, 1, 103)) << "a later lap";
}

// [Kaori-Chani] A client that stood still for 24 tics keeps its rings, unlike one that went on
// drawing, a tic a frame or 8, while it skipped this mirror as long. The last is how far the server
// is past the mirrors, which counts a long freeze whole.
TEST(SnapshotAnim, ARingOutlastsItsClientsFreezeButNotASkippedMirror)
{
	EXPECT_FALSE(ComputeMsRingRestarts(false, true, 24, 24, 24)) << "all in one frame";
	EXPECT_TRUE(ComputeMsRingRestarts(false, true, 24, 1, 1)) << "skipped as the client drew";
	EXPECT_TRUE(ComputeMsRingRestarts(false, true, 24, 8, 8)) << "though its catch-up covers that";
	EXPECT_EQ(24, ComputeAnimCatchUp(24));
	EXPECT_TRUE(ComputeMsRingRestarts(false, true, 25, 24, 24)) << "a frame drawn since its last";
	EXPECT_FALSE(ComputeMsRingRestarts(false, true, SNAP_MS_CATCHUP, 1, 1)) << "a short skip";
	EXPECT_TRUE(ComputeMsRingRestarts(false, true, SNAP_MS_CATCHUP + 1, 1, 1));
	EXPECT_FALSE(ComputeMsRingRestarts(false, true, 34, 34, SNAP_STALL_MOST))
		<< "a freeze of under two seconds, of which the client runs 34 tics";
	EXPECT_TRUE(ComputeMsRingRestarts(false, true, 34, 34, SNAP_STALL_MOST + 1));
	EXPECT_TRUE(ComputeMsRingRestarts(true, true, 24, 24, 24)) << "a new ring";
	EXPECT_TRUE(ComputeMsRingRestarts(false, false, 1, 1, 1)) << "not animated till now";
}

// [Kaori-Chani] A barrel that stood through a gap follows the server on, where one that moved, or
// that was told something new, has frames behind it no record shows.
TEST(SnapshotAnim, ARestartedRingSeedsUnlessItsMirrorRestsAsTold)
{
	EXPECT_FALSE(ComputeMsRestartSeeds(false, true, true));
	EXPECT_TRUE(ComputeMsRestartSeeds(false, false, true)) << "in a timed state";
	EXPECT_TRUE(ComputeMsRestartSeeds(false, true, false)) << "a record came";
	EXPECT_TRUE(ComputeMsRestartSeeds(true, true, true)) << "a new ring";
}

// [Kaori-Chani] States 1, 2 and 3 entered on server tics 100, 102 and 104, the second unrun.
static void animtest_Runs(SnapMsRing<int>& ring)
{
	memset(&ring, 0, sizeof(ring));
	ComputeMsPush(ring, 1, 10, 100, true);
	ComputeMsPush(ring, 2, 12, 102, false);
	ComputeMsPush(ring, 3, 14, 104, true);
}

// [Kaori-Chani] A resync to the third newest entry replays it and the two after, oldest first,
// with their runs; -1 leaves nothing to replay.
TEST(SnapshotAnim, AResyncReplaysFromItsEntryOn)
{
	SnapMsRing<int> ring;
	animtest_Runs(ring);
	SnapMsReplay<int> replay;
	ComputeMsReplayFrom(ring, 2, replay);
	ASSERT_EQ(3u, replay.count);
	EXPECT_EQ(0u, replay.next);
	EXPECT_EQ(1, replay.state[0]);
	EXPECT_EQ(3, replay.state[2]);
	EXPECT_TRUE(replay.ran[0]);
	EXPECT_FALSE(replay.ran[1]);
	ComputeMsReplayFrom(ring, -1, replay);
	EXPECT_EQ(0u, replay.count);
}

// [Kaori-Chani] A replay refuses the runs its states made and takes the one never run, whatever
// server tic the mirror enters them on.
TEST(SnapshotAnim, AReplayRefusesOnlyTheRunsItsStatesMade)
{
	SnapMsRing<int> ring;
	animtest_Runs(ring);
	SnapMsReplay<int> replay;
	ComputeMsReplayFrom(ring, 2, replay);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 1, 300, 0));
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 2, 302, 0));
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 304, 0));
	EXPECT_EQ(replay.count, replay.next);
}

// [Kaori-Chani] A replay the mirror turns aside from ends, the state judged by its ring alone.
TEST(SnapshotAnim, AReplayTurnedAsideEnds)
{
	SnapMsRing<int> ring;
	animtest_Runs(ring);
	SnapMsReplay<int> replay;
	ComputeMsReplayFrom(ring, 2, replay);
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 9, 300, 0));
	EXPECT_EQ(0u, replay.count);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 104, 0)) << "the ring ran it on that tic";
}

// [Kaori-Chani] With no replay, a run the ring made within the slack of the server tic is refused,
// one past it or an entry never run taken, and one before it refused by the mark (c44d11).
TEST(SnapshotAnim, ARunOnceRefusesARunWithinTheSlack)
{
	SnapMsRing<int> ring;
	animtest_Runs(ring);
	SnapMsReplay<int> replay;
	ComputeMsReplayFrom(ring, -1, replay);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 104, 0));
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 106, 2));
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 102, 2));
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 3, 107, 2));
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 101, 2)) << "before the tic it ran on";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 2, 102, 2)) << "entered with no run";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 5, 104, 2));
}

// [Kaori-Chani] A ring that starts over, or goes with its mirror, leaves what it ran and no more.
TEST(SnapshotAnim, KeptRunsAreRefusedAsTheRingsOwnWere)
{
	SnapMsRing<int> ring = {}, kept = {};
	ComputeMsPush(ring, 1, 0, 100, true);
	ComputeMsPush(ring, 2, 0, 100, false);
	ComputeMsPush(ring, 3, 0, 101, true);
	ComputeMsKeepRuns(ring, kept);
	EXPECT_EQ(2u, kept.count);
	SnapMsReplay<int> none = {};
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 1, 100, 0));
	EXPECT_TRUE(ComputeMsRunOnce(kept, none, 2, 100, 0)) << "entered, never run";
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 3, 101, 0));
	EXPECT_TRUE(ComputeMsRunOnce(kept, none, 3, 102, 0)) << "a later pass";
	// [Kaori-Chani] A second gap adds its own, the newest staying.
	ring.count = 0;
	for (int k = 0; k < (int)SNAP_MS_RING - 1; ++k)
		ComputeMsPush(ring, 10 + k, 0, 110 + k, true);
	ComputeMsKeepRuns(ring, kept);
	EXPECT_EQ(SNAP_MS_RING, kept.count);
	EXPECT_TRUE(ComputeMsRunOnce(kept, none, 1, 100, 0)) << "pushed out";
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 3, 101, 0));
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 24, 124, 0));
}

// [MGOOOOOO] One the server told of by itself stays for its own tic alone there, as the walk may owe the laps before it still.
TEST(SnapshotAnim, AKeptRunTheServerToldOfStandsForItsOwnTic)
{
	SnapMsRing<int> ring = {}, kept = {};
	ComputeMsPush(ring, 7, 0, 100, true);
	ComputeMsPushTold(ring, 7, 0, 106);
	ComputeMsPush(ring, 8, 0, 107, true);
	ComputeMsKeepRuns(ring, kept);
	SnapMsReplay<int> none = {};
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 7, 106, 0));
	EXPECT_TRUE(ComputeMsRunOnce(kept, none, 7, 103, 0)) << "a lap before it";
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 7, 100, 0)) << "the walk's own";
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 8, 106, 0)) << "the walk's stands for all before it";
	SnapMsRing<int> next = {};
	ComputeMsPushTold(next, 8, 0, 110);
	ComputeMsKeepRuns(next, kept);
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 8, 107, 0)) << "the run kept before";
	EXPECT_TRUE(ComputeMsRunOnce(kept, none, 8, 109, 0));
}

// [MGOOOOOO] A walk that owes 34 tics as its client froze goes round a loop of three states past the run the server told of on its last tic, and doesn't make that one again as it gets there.
TEST(SnapshotAnim, AToldRunOutlastsTheWalkThatComesToIt)
{
	SnapMsRing<int> ring = {}, kept = {};
	SnapMsReplay<int> none = {};
	ComputeMsPush(ring, 1, 0, 100, true);
	ComputeMsSpareTold(ring, kept, 2);
	ComputeMsPushTold(ring, 2, 0, 134);
	for (int clock = 101; clock < 134; ++clock)
	{
		const int state = 1 + (clock - 100) % 3;
		EXPECT_TRUE(ComputeMsRunOnce(ring, none, state, clock, 0) && ComputeMsRunOnce(kept, none, state, clock, 0)) << clock;
		ComputeMsSpareTold(ring, kept, state);
		ComputeMsPush(ring, state, 0, clock, true);
	}
	EXPECT_TRUE(ComputeMsRunOnce(ring, none, 2, 134, 0)) << "the ring forgot it";
	ASSERT_EQ(1u, kept.count) << "none but the told one";
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 2, 134, 0));
	EXPECT_EQ(1, ComputeMsRunsOn(ring, 2, 134) + ComputeMsRunsOn(kept, 2, 134)) << "moved, not copied";
}

// [MGOOOOOO] An entry of the state the ring stands in pushes nothing out.
TEST(SnapshotAnim, AStateEnteredAgainPushesNoToldRunOut)
{
	SnapMsRing<int> ring = {}, kept = {};
	ComputeMsPushTold(ring, 50, 0, 120);
	for (int k = 1; k < (int)SNAP_MS_RING; ++k)
		ComputeMsPush(ring, k, 0, 100 + k, true);
	ComputeMsSpareTold(ring, kept, (int)SNAP_MS_RING - 1);
	EXPECT_EQ(0u, kept.count);
	ComputeMsSpareTold(ring, kept, 60);
	EXPECT_EQ(1u, kept.count);
}

// [MGOOOOOO] A loop's state is one entry over its laps, so the lap before its last is kept too, for a word of the last that comes after the ring started over and is taken back.
TEST(SnapshotAnim, AKeptRunKeepsTheLapBeforeIt)
{
	SnapMsRing<int> ring = {}, kept = {};
	for (int clock = 100; clock <= 106; clock += 3)
		ComputeMsPush(ring, 7, clock, clock, true);
	ComputeMsKeepRuns(ring, kept);
	ASSERT_EQ(1u, kept.count);
	EXPECT_FALSE(kept.e[kept.head].told);
	ComputeMsMarkTold(kept, 7);
	ComputeMsForgetTold(kept);
	SnapMsReplay<int> none = {};
	EXPECT_TRUE(ComputeMsRunOnce(kept, none, 7, 106, 0)) << "taken back";
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 7, 103, 0));
	EXPECT_FALSE(ComputeMsRunOnce(kept, none, 7, 100, 0));
}

// [Doruk-Aksoy] A quarter-tic loop enters its state twice in one server tic, each at its own place (its carry before entry), and both run once.
TEST(SnapshotAnim, ARunOnceTellsTwoEntriesOfOneTicApart)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	SnapMsReplay<int> replay;
	ComputeMsReplayFrom(ring, -1, replay);
	ComputeMsPush(ring, 3, 400, 500, true, 0xC000);
	ComputeMsPush(ring, 4, 400, 500, true, 0x8000);
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 3, 500, 0, 0x4000)) << "later in the tic";
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 500, 0, 0xC000)) << "the run it made";
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 500, 0, 0xE000)) << "earlier in the tic than its run";
	ComputeMsPush(ring, 3, 400, 500, true, 0x4000);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 500, 0, 0x4000)) << "the second run, made";
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 501, 1, 0x8000)) << "a run within the slack, wherever in its tic";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 3, 501, 0, 0xC000)) << "the next tic";
	// [Doruk-Aksoy] A call that knows no place is judged by whole tics, as before, and a push without one keeps the entry's.
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 4, 500, 0)) << "its tic ran it";
	ComputeMsPush(ring, 3, 401, 500, false);
	EXPECT_TRUE(ring.e[ring.head].ran) << "the same entry, its run kept";
	EXPECT_EQ(0x4000, ring.e[ring.head].pos);
}

// [Doruk-Aksoy] features/subtic: a lap the mirror ran half way into a tic, then the record that tells that lap, whose set enters it at 0.
TEST(SnapshotAnim, ARecordsSetDoesNotRunTheLapItsMirrorMadeThatTic)
{
	SnapMsRing<int> ring = {};
	SnapMsReplay<int> replay = {};
	ComputeMsPush(ring, 2, 434, 434, true, 0x8000);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 2, 434, 0, ComputeMsEntryPlace(true, 0))) << "the lap the record tells";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 2, 434, 0, ComputeMsEntryPlace(false, 0))) << "a later lap of the tic the mirror walks to";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 2, 435, 0, ComputeMsEntryPlace(true, 0))) << "the next tic's";
}

// [Kaori-Chani] 4bc44d9's observer: a loop ran on 939 and 943, a stale record set it back to 939,
// and neither lap runs again, while the next one and another state's earlier run still do (c44d11).
TEST(SnapshotAnim, ALoopSetBackALapRunsNoLapItRan)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	ComputeMsPush(ring, 3, 729, 939, true);
	ComputeMsPush(ring, 3, 732, 943, true);
	SnapMsReplay<int> replay;
	ComputeMsReplayFrom(ring, -1, replay);
	const int slack = ComputeMsRunSlack(4);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 939, slack)) << "the record's own lap";
	ComputeMsPush(ring, 3, 739, 939, false);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 3, 943, slack)) << "the lap after it";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 3, 947, slack));
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 5, 938, slack)) << "a branch's own state";
}

// [Kaori-Chani] An entry keeps the newest tic it ran on through re-entries, the ring answering for
// a state across its entries, and a replay's unrun entry is refused at or before it (c44d11).
TEST(SnapshotAnim, ARunsMarkIsTheStatesNewestRun)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	ComputeMsPush(ring, 1, 10, 100, false);
	EXPECT_EQ(SNAP_MS_NORUN, ring.e[ring.head].ranClock);
	ComputeMsPush(ring, 1, 12, 102, true);
	ComputeMsPush(ring, 1, 14, 101, true);
	ComputeMsPush(ring, 1, 15, 106, false);
	EXPECT_EQ(102, ring.e[ring.head].ranClock);
	ComputeMsPush(ring, 2, 16, 107, true);
	ComputeMsPush(ring, 1, 18, 104, false);
	EXPECT_EQ(102, ComputeMsRanClock(ring, 1));
	EXPECT_EQ(107, ComputeMsRanClock(ring, 2));
	EXPECT_EQ(SNAP_MS_NORUN, ComputeMsRanClock(ring, 9));
	SnapMsReplay<int> replay;
	ComputeMsReplayFrom(ring, 1, replay);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 2, 107, 0)) << "run on that tic";
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 1, 102, 0)) << "unrun in the replay, run since";
	ComputeMsReplayFrom(ring, 0, replay);
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 1, 103, 0));
}

// [Kaori-Chani] The floor is the newest record off the chain, none where every record is on it.
TEST(SnapshotAnim, ADeathsFloorIsTheNewestRecordOffItsChain)
{
	const bool off[] = { false, false, true, true };
	const int tics[] = { 615, 612, 609, 603 };
	EXPECT_EQ(609, ComputeMsElsewhereTic(off, tics, 4));
	EXPECT_EQ(SNAP_MS_NORUN, ComputeMsElsewhereTic(off, tics, 2));
	EXPECT_EQ(SNAP_MS_NORUN, ComputeMsElsewhereTic(off, tics, 0));
}

// [Kaori-Chani] 4bc44d7's id 100: walked back to 606 past a flight record at 609, its 8-tic head is
// cut by 3, never to under a tic, and a floor at or before the departure cuts nothing (c44d11).
TEST(SnapshotAnim, AWalkBackPastAFlightRecordCutsItsHead)
{
	EXPECT_EQ(3, ComputeMsDepartureCut(606, 609, 8));
	EXPECT_EQ(7, ComputeMsDepartureCut(606, 620, 8));
	EXPECT_EQ(0, ComputeMsDepartureCut(606, 606, 8));
	EXPECT_EQ(0, ComputeMsDepartureCut(606, SNAP_MS_NORUN, 8));
	EXPECT_EQ(0, ComputeMsDepartureCut(606, 609, 1));
	EXPECT_EQ(0, ComputeMsDepartureCut(606, 609, -1)) << "a head that never ends";
}

// [Kaori-Chani] 4bc44d11's id 100: walked back to 638 past a flight record at 639, the server's
// Death on 641 sets its head there, cut by 3, and with none told the floor's cut stands (c44d15).
TEST(SnapshotAnim, ATheToldHeadsEntryIsItsDeparture)
{
	EXPECT_EQ(641, ComputeMsToldFloor(639, true, 641));
	EXPECT_EQ(639, ComputeMsToldFloor(639, false, 641));
	EXPECT_EQ(3, ComputeMsDepartureCut(638, ComputeMsToldFloor(639, true, 641), 8));
	EXPECT_EQ(1, ComputeMsDepartureCut(638, ComputeMsToldFloor(639, false, 641), 8));
}

// [Kaori-Chani] The slack stays under a state's stay, so two of its entries are never one run.
TEST(SnapshotAnim, ARunsSlackStaysUnderItsStatesStay)
{
	EXPECT_EQ(SNAP_MS_SLACK, ComputeMsRunSlack(-1)) << "a state that never ends";
	EXPECT_EQ(0, ComputeMsRunSlack(0));
	EXPECT_EQ(0, ComputeMsRunSlack(1));
	EXPECT_EQ(2, ComputeMsRunSlack(3));
	EXPECT_EQ(SNAP_MS_SLACK, ComputeMsRunSlack(SNAP_MS_SLACK + 1));
	EXPECT_EQ(SNAP_MS_SLACK, ComputeMsRunSlack(35));
}

// [Kaori-Chani] A resync's entry is the record's own within the state's longest stay and the
// slack either way, and any entry of a state that never ends.
TEST(SnapshotAnim, AResyncsEntryIsItsOwnOnlyWithinItsStay)
{
	EXPECT_TRUE(ComputeMsSameRun(100, 108, 4, 0));
	EXPECT_TRUE(ComputeMsSameRun(108, 100, 4, 0));
	EXPECT_FALSE(ComputeMsSameRun(100, 109, 4, 0)) << "a loop's earlier entry";
	EXPECT_FALSE(ComputeMsSameRun(109, 100, 4, 0));
	EXPECT_TRUE(ComputeMsSameRun(0, 1000, -1, 0));
	EXPECT_TRUE(ComputeMsSameRun(0, 1000, -1, 4)) << "a state that never ends has no lap";
}

// [Kaori-Chani] A mirror entered a loop's 44-tic state on 1048, which the server, frozen from that
// tic to 1191, entered on 1192: one visit by the tics that ran, and two by the clock's.
TEST(SnapshotAnim, AnEntryAFreezeHeldTheServerFromIsTheSameVisit)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	ComputeMsPush(ring, 2, 468, 1048, true);
	EXPECT_EQ(-1, ComputeMsResyncAt(ring, 2, 44, 612));
	EXPECT_FALSE(ComputeMsSameRun(1048, 1192, 44, 45));
	const int held = ComputeMsHeldBetween(1048, 1192, 1);
	EXPECT_EQ(143, held);
	EXPECT_EQ(0, ComputeMsResyncAt(ring, 2, 44, 612 - held));
	EXPECT_TRUE(ComputeMsSameRun(1048, 1192 - held, 44, 45));
	EXPECT_EQ(-143, ComputeMsHeldBetween(1192, 1048, 1)) << "the ring's the later";
	EXPECT_EQ(0, ComputeMsHeldBetween(1192, 1192, 0));
	EXPECT_FALSE(ComputeMsSameRun(1048, 1236 - ComputeMsHeldBetween(1048, 1236, 45), 44, 45))
		<< "a lap on is another visit, freeze or not";
}

// [Kaori-Chani] A resync's entry a lap of its state's loop from the record's is the lap before, as
// A_Tracer's two 2-tic states enter each 4 tics, so the record's state runs on its own tic.
TEST(SnapshotAnim, AResyncsEntryALapBeforeIsAnotherVisit)
{
	EXPECT_FALSE(ComputeMsSameRun(529, 533, 2, 4)) << "the tracer's state 1, a lap before";
	EXPECT_FALSE(ComputeMsSameRun(533, 529, 2, 4));
	EXPECT_TRUE(ComputeMsSameRun(532, 533, 2, 4)) << "a tic off, the same visit";
	EXPECT_TRUE(ComputeMsSameRun(530, 533, 2, 4)) << "under a lap";
	EXPECT_TRUE(ComputeMsSameRun(100, 104, 4, 0)) << "no loop, as before";
}

// [Kaori-Chani] An entry by its place, 0 the newest.
TEST(SnapshotAnim, ARingsEntryIsFoundByItsPlace)
{
	SnapMsRing<int> ring;
	animtest_Runs(ring);
	EXPECT_EQ(3, ComputeMsEntryAt(ring, 0).state);
	EXPECT_EQ(102, ComputeMsEntryAt(ring, 1).clock);
	EXPECT_EQ(1, ComputeMsEntryAt(ring, 2).state);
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

TEST(SnapshotAnim, AMirrorAgreesOnTheFrameAlongAChainThatMeetsTheWire)
{
	static const struct { bool sameFrame; int mirror, tics, wire; bool want; } cases[] =
	{
		{ true, 10, 0, 12, false },		// a Spawn()'s zero-tic first frame on the loop's frame: taken
		{ true, 10, 1, 12, true },		// the same chain behind a one-tic first frame: agreed
		{ false, 10, 0, 12, false },	// another sprite on the zero-tic first frame: taken
		{ false, 12, 2, 12, false },	// another frame on the wire's own state: taken
		{ true, 12, 2, 12, true },		// on the wire's state: agreed
		{ true, 12, -1, 12, true },		// resting on the wire's state: agreed
		{ true, 12, 2, 0, true },		// no wire state to compare: agreed
		{ true, 12, 0, 0, false },		// no wire state, at zero tics: taken
		{ true, 12, 2, 10, true },		// ahead of the wire on its chain: agreed
		{ true, 5, 2, 1, true },		// around a loop's end: agreed
		{ true, 1, 2, 20, false },		// chains that never meet: taken
		{ true, 20, 2, 28, true },		// the wire at the walk's last step: agreed
		{ true, 20, 2, 29, false },		// the wire past the walk: taken
		{ true, 40, 2, 13, false },		// both chains end first: taken
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_EQ(cases[i].want, ComputeMirrorAgrees(cases[i].sameFrame, cases[i].mirror, cases[i].tics,
			cases[i].wire, animtest_Next))
			<< "case " << i << ": mirror " << cases[i].mirror << ", wire " << cases[i].wire;
	}
}

// [Kaori-Chani] A record reads a fresh ring as seeded only on the tic it was seeded.
TEST(SnapshotAnim, ARecordReadsAFreshRingAsSeededOnlyOnItsSeedTic)
{
	EXPECT_FALSE(ComputeMsRecordSeeded(true, true, false, 90, 100)) << "a new one, animated since";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, true, true, 90, 100)) << "a new mirror's first tic";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, false, false, 90, 100)) << "re-seeded by a gap";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, false, true, 90, 100));
	EXPECT_FALSE(ComputeMsRecordSeeded(false, false, true, 90, 100)) << "a record set its state";
	EXPECT_FALSE(ComputeMsRecordSeeded(false, true, false, 90, 100));
}

// [Kaori-Chani] A joining client's mirror, its ring started over as it loaded with tic 100 the
// newest, walks by itself to a tic before its effect's state as the first record names that.
TEST(SnapshotAnim, ARecordOfAStateEnteredSinceARingStartedOverIsNoSeed)
{
	EXPECT_FALSE(ComputeMsRecordSeeded(true, false, false, 190, 100)) << "the effect it is due";
	EXPECT_FALSE(ComputeMsRecordSeeded(true, false, false, 101, 100));
	EXPECT_TRUE(ComputeMsRecordSeeded(true, false, false, 100, 100)) << "entered in the gap";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, false, false, INT_MIN, 100)) << "an age at its cap";
	EXPECT_TRUE(ComputeMsRecordSeeded(true, false, true, 101, 100)) << "on the tic it was seeded";
}

// [Kaori-Chani] A death entry's walk lands on the named state, passes zero-tic states, and ends at
// a timed, held or random-duration state or past its limit.
TEST(SnapshotAnim, ADeathEntrysWalkLandsPassesOrEnds)
{
	EXPECT_EQ(SNAP_MS_STEP_LANDS, ComputeMsEntryStep(true, true, 0)) << "the entry itself";
	EXPECT_EQ(SNAP_MS_STEP_LANDS, ComputeMsEntryStep(true, false, 2));
	EXPECT_EQ(SNAP_MS_STEP_PASSES, ComputeMsEntryStep(false, false, 0));
	EXPECT_EQ(SNAP_MS_STEP_PASSES, ComputeMsEntryStep(false, false, SNAP_MS_ENTRY_STEPS - 1));
	EXPECT_EQ(SNAP_MS_STEP_OFF, ComputeMsEntryStep(false, false, SNAP_MS_ENTRY_STEPS));
	EXPECT_EQ(SNAP_MS_STEP_OFF, ComputeMsEntryStep(false, true, 1)) << "a timed state first: 8 tics, -1, a range or a fraction of a tic";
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

// [Kaori-Chani] Layer states: Ready 100, Fire 110 to 113 back to it, zero-tic 116, 118, 140, 141,
// Flash 120 to 121, a held 130, single tics 150 to 170, and loops 180 to 181 and 190 to 192.
static int pspr_Next(int s)
{
	switch (s)
	{
	case 100:	return 100;
	case 110:	return 111;
	case 111:	return 112;
	case 112:	return 113;
	case 113:	return 100;
	case 115:	return 116;
	case 116:	return 117;
	case 120:	return 121;
	case 125:	return 130;
	case 140:	return 141;
	case 141:	return 140;
	case 180:	return 181;
	case 181:	return 180;
	case 190:	return 191;
	case 191:	return 192;
	case 192:	return 190;
	}
	return ((s >= 150) && (s < 170)) ? (s + 1) : 0;
}

static int pspr_Tics(int s)
{
	switch (s)
	{
	case 110: case 116: case 118: case 120: case 140: case 141:
		return 0;
	case 111: case 113: case 117: case 121:
		return 2;
	case 112:
		return 3;
	case 130:
		return -1;
	}
	return 1;
}

TEST(SnapshotAnim, PsprReachCountsTheTicsToEnterAState)
{
	EXPECT_EQ(2, ComputePsprReach(111, 2, 112, 2, pspr_Next, pspr_Tics)) << "its tics left";
	EXPECT_EQ(-1, ComputePsprReach(111, 2, 112, 1, pspr_Next, pspr_Tics)) << "past the budget";
	EXPECT_EQ(-1, ComputePsprReach(0, 1, 111, 9, pspr_Next, pspr_Tics)) << "no state";
	EXPECT_EQ(-1, ComputePsprReach(130, -1, 100, 9, pspr_Next, pspr_Tics)) << "held for good";
	EXPECT_EQ(-1, ComputePsprReach(121, 2, 100, 9, pspr_Next, pspr_Tics)) << "the chain ends";
	EXPECT_EQ(1, ComputePsprReach(125, 1, 130, 5, pspr_Next, pspr_Tics)) << "into a held state";
	EXPECT_EQ(-1, ComputePsprReach(125, 1, 100, 5, pspr_Next, pspr_Tics)) << "past a held state";
	EXPECT_EQ(-1, ComputePsprReach(140, 0, 100, 5, pspr_Next, pspr_Tics)) << "a zero-tic loop";
	EXPECT_EQ(1, ComputePsprReach(115, 1, 117, 1, pspr_Next, pspr_Tics)) << "a zero-tic state";
	EXPECT_EQ(2, ComputePsprReach(113, 2, 100, 2, pspr_Next, pspr_Tics)) << "back to Ready";
}

TEST(SnapshotAnim, PsprLandingRestsInTheFirstTimedState)
{
	EXPECT_EQ(111, ComputePsprLanding(110, pspr_Next, pspr_Tics)) << "past Fire's head";
	EXPECT_EQ(111, ComputePsprLanding(111, pspr_Next, pspr_Tics)) << "a timed state itself";
	EXPECT_EQ(130, ComputePsprLanding(130, pspr_Next, pspr_Tics)) << "a held one too";
	EXPECT_EQ(0, ComputePsprLanding(118, pspr_Next, pspr_Tics)) << "the chain ends";
	EXPECT_EQ(0, ComputePsprLanding(140, pspr_Next, pspr_Tics)) << "a zero-tic loop";
	EXPECT_EQ(0, ComputePsprLanding(0, pspr_Next, pspr_Tics)) << "no state";
}

// [Kaori-Chani] A layer goes on by itself only round its own loop, a longer one's every state being
// its records' to tell.
TEST(SnapshotAnim, PsprLoopsOnlyOnItsOwnState)
{
	EXPECT_TRUE(ComputePsprLoops(100, pspr_Next, pspr_Tics)) << "Ready";
	EXPECT_TRUE(ComputePsprLoops(130, pspr_Next, pspr_Tics)) << "held for good";
	EXPECT_TRUE(ComputePsprLoops(0, pspr_Next, pspr_Tics)) << "no state";
	EXPECT_FALSE(ComputePsprLoops(111, pspr_Next, pspr_Tics)) << "a shot's";
	EXPECT_FALSE(ComputePsprLoops(180, pspr_Next, pspr_Tics)) << "a loop of two";
	EXPECT_FALSE(ComputePsprLoops(121, pspr_Next, pspr_Tics)) << "a chain that ends";
}

// [Kaori-Chani] sv_fastweapons shortens a layer's stays, the weapon's own actionless ones to none.
TEST(SnapshotAnim, PsprStayIsTheEnginesUnderFastWeapons)
{
	EXPECT_EQ(ComputePsprStay(8, false, true, 0), 8);
	EXPECT_EQ(ComputePsprStay(-1, true, true, 0), -1);
	EXPECT_EQ(ComputePsprStay(8, false, true, 1), 1);
	EXPECT_EQ(ComputePsprStay(0, true, false, 1), 1) << "a zero-tic state too";
	EXPECT_EQ(ComputePsprStay(8, true, true, 2), 1);
	EXPECT_EQ(ComputePsprStay(8, false, true, 2), 0) << "passed through";
	EXPECT_EQ(ComputePsprStay(8, false, false, 2), 1) << "the flash's stays at one";
}

TEST(SnapshotAnim, PsprLeftIsTheThinksAStayTakes)
{
	EXPECT_EQ(ComputePsprLeft(5, false), 5);
	EXPECT_EQ(ComputePsprLeft(5, true), 3) << "two a think, the odd one alone";
	EXPECT_EQ(ComputePsprLeft(4, true), 2);
	EXPECT_EQ(ComputePsprLeft(1, true), 1);
	EXPECT_EQ(ComputePsprLeft(-1, true), 0) << "held for good";
	EXPECT_EQ(ComputePsprLeft(0, false), 0);
}

TEST(SnapshotAnim, EntriesMissedCountsRoundTheSixBits)
{
	EXPECT_EQ(ComputeEntriesMissed(7, 7), 0);
	EXPECT_EQ(ComputeEntriesMissed(9, 7), 2);
	EXPECT_EQ(ComputeEntriesMissed(1, 254), 3) << "a byte's count against six bits";
	EXPECT_EQ(ComputeEntriesMissed(31, 0), 31);
	EXPECT_EQ(ComputeEntriesMissed(32, 0), 0) << "as far behind as ahead";
	EXPECT_EQ(ComputeEntriesMissed(7, 9), 0) << "the layer is ahead";
}

TEST(SnapshotAnim, AJumpIsWithinARecordUpToItsNumber)
{
	EXPECT_TRUE(ComputeJumpWithin(5, 5));
	EXPECT_TRUE(ComputeJumpWithin(4, 5));
	EXPECT_FALSE(ComputeJumpWithin(6, 5));
	EXPECT_TRUE(ComputeJumpWithin(255, 0)) << "round the wrap";
	EXPECT_FALSE(ComputeJumpWithin(0, 255));
	EXPECT_TRUE(ComputeJumpWithin(0, 127));
	EXPECT_FALSE(ComputeJumpWithin(0, 128));
}

// [Kaori-Chani] A frozen player's layer stands still, so its dates move by the tics it missed.
TEST(SnapshotAnim, PsprStoodCountsTheTicsNotThoughtIn)
{
	EXPECT_EQ(ComputePsprStood(500, 0), 0) << "the first think";
	EXPECT_EQ(ComputePsprStood(500, 499), 0) << "each tic";
	EXPECT_EQ(ComputePsprStood(500, 500), 0) << "twice in one";
	EXPECT_EQ(ComputePsprStood(500, 489), 10) << "ten missed";
	EXPECT_EQ(ComputePsprStood(3, 500), 0) << "a new game's clock";
}

// [Kaori-Chani] A state entered again runs out a whole stay later than the entry the layer knows,
// so a stay's own tics, a tic or two late, say nothing.
TEST(SnapshotAnim, PsprReenteredTakesHalfAStayPastTheKnownEntry)
{
	EXPECT_FALSE(ComputePsprReentered(100, 100, 8)) << "a button alone";
	EXPECT_FALSE(ComputePsprReentered(100, 103, 8)) << "the server three tics late";
	EXPECT_TRUE(ComputePsprReentered(100, 104, 8)) << "half a stay";
	EXPECT_TRUE(ComputePsprReentered(100, 108, 8)) << "round again on time";
	EXPECT_FALSE(ComputePsprReentered(100, 92, 8)) << "an entry already run";
	EXPECT_TRUE(ComputePsprReentered(100, 101, 1)) << "a one-tic stay";
	EXPECT_FALSE(ComputePsprReentered(100, 100, 1));
	EXPECT_FALSE(ComputePsprReentered(100, 140, 0)) << "no stay to go round";
	EXPECT_FALSE(ComputePsprReentered(100, 140, -1)) << "one held for good";
}

TEST(SnapshotAnim, PsprEntryWalkLandsThroughZeroTicStatesOnly)
{
	EXPECT_EQ(1, ComputePsprEntryWalk(110, 111, pspr_Next, pspr_Tics)) << "past Fire's head";
	EXPECT_EQ(0, ComputePsprEntryWalk(111, 111, pspr_Next, pspr_Tics)) << "the entry itself";
	EXPECT_EQ(1, ComputePsprEntryWalk(120, 121, pspr_Next, pspr_Tics)) << "past Flash's head";
	EXPECT_EQ(-1, ComputePsprEntryWalk(110, 112, pspr_Next, pspr_Tics)) << "a timed state first";
	EXPECT_EQ(-1, ComputePsprEntryWalk(140, 100, pspr_Next, pspr_Tics)) << "a zero-tic loop";
	EXPECT_EQ(-1, ComputePsprEntryWalk(0, 111, pspr_Next, pspr_Tics)) << "no entry";
	EXPECT_EQ(-1, ComputePsprEntryWalk(118, 111, pspr_Next, pspr_Tics)) << "the chain ends";
}

// [Kaori-Chani] A weapon by int: Ready 1 to 3, 2 and 3 its loop, a branch its head jumps to 4, a
// Select 5 whose jump goes to a raise 6, 7 or a frame 8 before Ready, and a chain that ends, 9.
static int RaiseNext(int s)
{
	static const int next[] = { 0, 2, 3, 2, 4, 5, 7, 6, 1, 0 };
	return next[s];
}
static bool RaiseMoves(int s) { return (s == 5) || (s == 7); }

TEST(SnapshotAnim, PsprRaisedByARecordPastTheRaise)
{
	const auto raised = [](int rec) {
		return ComputePsprRaised(true, false, 1, 5, rec, RaiseNext, RaiseMoves); };
	EXPECT_TRUE(raised(1));
	EXPECT_TRUE(raised(3));		// anywhere on Ready's chain
	EXPECT_TRUE(raised(4));		// where Ready's head jumped
	EXPECT_TRUE(raised(9));
	EXPECT_FALSE(raised(5));	// still on Select
	EXPECT_FALSE(raised(6));	// where Select jumped, a raise ahead of it
	EXPECT_FALSE(raised(8));	// or Ready itself, which runs then
}

TEST(SnapshotAnim, PsprRaisedOnlyWhileRaisingAndNotByAShot)
{
	EXPECT_FALSE(ComputePsprRaised(false, false, 1, 5, 1, RaiseNext, RaiseMoves));
	EXPECT_FALSE(ComputePsprRaised(true, true, 1, 5, 4, RaiseNext, RaiseMoves));
	EXPECT_TRUE(ComputePsprRaised(true, true, 1, 5, 2, RaiseNext, RaiseMoves));
}

// [Kaori-Chani] A record's weapon is up on a shot, past its raise, or where its state is unknown.
TEST(SnapshotAnim, PsprUpOnAShotOrPastTheRaise)
{
	const auto up = [](bool bFires, int rec) {
		return ComputePsprUp(bFires, 1, 5, rec, RaiseNext, RaiseMoves); };
	EXPECT_TRUE(up(false, 0));
	EXPECT_TRUE(up(true, 8));
	EXPECT_TRUE(up(false, 2));
	EXPECT_FALSE(up(false, 5));
	EXPECT_FALSE(up(false, 6));
}

// [Kaori-Chani] A raise waits at its top only for a held weapon records come for, none yet up.
TEST(SnapshotAnim, RaiseWaitsForTheRecordThatHasItUp)
{
	EXPECT_TRUE(ComputeRaiseWaits(true, true, false));
	EXPECT_FALSE(ComputeRaiseWaits(true, true, true));
	EXPECT_FALSE(ComputeRaiseWaits(true, false, false));
	EXPECT_FALSE(ComputeRaiseWaits(false, true, false));
}

// [Kaori-Chani] A raise drops what waits from before its switch, and keeps the new weapon's and a
// further one's, which the server won't tell again.
TEST(SnapshotAnim, PsprStaleOnlyFromBeforeTheSwitch)
{
	EXPECT_TRUE(ComputePsprStale(false, true, 10, 12));
	EXPECT_TRUE(ComputePsprStale(false, true, 14, 12)) << "the one put away, still lowering";
	EXPECT_TRUE(ComputePsprStale(false, false, 12, 12)) << "one passed over";
	EXPECT_FALSE(ComputePsprStale(false, false, 13, 12)) << "a further switch's";
	EXPECT_FALSE(ComputePsprStale(true, false, 13, 12));
	EXPECT_FALSE(ComputePsprStale(true, true, 11, 12)) << "a weapon brought up over itself";
}

// [Kaori-Chani] A rail comes a moment before its tic's record, so the newest may still have the
// gun put away, whose shots are over once it is idle with a switch told.
TEST(SnapshotAnim, ShotIsTheToldWeaponsWhereTheRecordsIsBehindTheSwitch)
{
	EXPECT_TRUE(ComputeShotIsTold(true, 5, 12)) << "in hand since long before the switch";
	EXPECT_TRUE(ComputeShotIsTold(true, 12, 12));
	EXPECT_FALSE(ComputeShotIsTold(true, 13, 12)) << "brought up after it, as a morph's too";
	EXPECT_FALSE(ComputeShotIsTold(false, 5, 12)) << "still firing as the switch is told";
}

// [Kaori-Chani] A raise of this client's own runs on by itself until a record comes for it.
TEST(SnapshotAnim, PsprWaitsForARecordButOnARaiseNoneHasMet)
{
	EXPECT_TRUE(ComputePsprWaits(false, false, false));
	EXPECT_TRUE(ComputePsprWaits(false, false, true));
	EXPECT_TRUE(ComputePsprWaits(false, true, true));
	EXPECT_FALSE(ComputePsprWaits(false, true, false));
	EXPECT_FALSE(ComputePsprWaits(true, false, true));
}

// [Kaori-Chani] Ready's spawners wait for the weapon, any other entry's run at once.
TEST(SnapshotAnim, PsprEntryRunsReadysOnlyOnAWeaponHeld)
{
	EXPECT_TRUE(ComputePsprEntryRuns(false, false));
	EXPECT_TRUE(ComputePsprEntryRuns(true, true));
	EXPECT_FALSE(ComputePsprEntryRuns(true, false));
}

// [Doruk-Aksoy] A record of the weapon switched to ends the last one's lowering here, as the server's is over.
TEST(SnapshotAnim, PsprRecordBringsUpOnlyThePendingWeapon)
{
	EXPECT_TRUE(ComputePsprBringsUp(false, true, true, 100, 100)) << "its first record";
	EXPECT_TRUE(ComputePsprBringsUp(false, true, true, 103, 100));
	EXPECT_FALSE(ComputePsprBringsUp(false, false, true, 100, 100)) << "a weapon no switch told of";
	EXPECT_FALSE(ComputePsprBringsUp(true, true, true, 100, 100)) << "one already held, brought up over itself";
	EXPECT_FALSE(ComputePsprBringsUp(true, false, true, 100, 100));
	EXPECT_FALSE(ComputePsprBringsUp(false, true, false, 100, 90)) << "a record from before a switch away, the newest still of the other weapon";
	EXPECT_FALSE(ComputePsprBringsUp(false, true, true, 99, 100)) << "one from before a switch away and back";
}

// [Kaori-Chani] The walk's int states by next, tics, range, Fast and Slow: 1 to 3 loop, 4 ends, 5
// holds, 6 loops at zero tics, 7 to 9 are random, Fast and Slow, 10 to 12 lead to them, 13 to 5.
namespace {
struct AnimWalkInfo { int next, tics, range; bool fast, slow; int frac; };
static const AnimWalkInfo animtest_Walks[] = { { 0, 0, 0, false, false },
	{ 2, 4, 0, false, false }, { 3, 3, 0, false, false }, { 1, 5, 0, false, false },
	{ 0, 2, 0, false, false }, { 5, -1, 0, false, false }, { 6, 0, 0, false, false },
	{ 4, 2, 3, false, false }, { 4, 2, 0, true, false }, { 4, 2, 0, false, true },
	{ 7, 1, 0, false, false }, { 8, 1, 0, false, false }, { 9, 1, 0, false, false },
	{ 5, 1, 0, false, false }, { 15, 2, 0, false, false }, { 14, 3, 0, false, false, 0x8000 } };
struct AnimWalkOps
{
	int Next(int s) const { return animtest_Walks[s].next; }
	int Tics(int s) const { return animtest_Walks[s].tics; }
	int Range(int s) const { return animtest_Walks[s].range; }
	bool Fast(int s) const { return animtest_Walks[s].fast; }
	bool Slow(int s) const { return animtest_Walks[s].slow; }
	int Frac(int s) const { return animtest_Walks[s].frac; }
	int64_t Raw(int s) const { return (int64_t)animtest_Walks[s].tics * 65536; }
};
// [Doruk-Aksoy] The walk's states played at speed 2, each lasting half its tics.
struct AnimHalfWalkOps : AnimWalkOps
{
	int64_t Raw(int s) const { return (int64_t)animtest_Walks[s].tics * 32768; }
};
// [Doruk-Aksoy] The walk with state 1 lasting 6.33 tics and state 2 half a tic.
struct AnimSlowSpawnOps : AnimWalkOps
{
	int64_t Raw(int s) const { return (s == 1) ? 414843 : (s == 2) ? 32768 : AnimWalkOps::Raw(s); }
};
// [Kaori-Chani] The same states for the reach, `lands` the one a synced draw takes to any state.
struct AnimReachOps
{
	int lands;
	int Next(int s) const { return animtest_Walks[s].next; }
	int Tics(int s) const { return animtest_Walks[s].tics; }
	bool Lands(int s, int) const { return s == lands; }
};
}

// [Kaori-Chani] A spawn's stay of 4 cut to 3 enters 3 five tics on, and the longest that fits
// wins; past the cut, a random or endless state, the chain's end or its steps, the full stay.
TEST(SnapshotAnim, ASpawnsStayFitsItsSeedRecordsEntry)
{
	EXPECT_EQ(3, ComputeMsSpawnStay(1, 4, 3, 3, 5, AnimWalkOps()));
	EXPECT_EQ(4, ComputeMsSpawnStay(1, 4, 3, 2, 3, AnimWalkOps())) << "uncut";
	EXPECT_EQ(1, ComputeMsSpawnStay(1, 4, 3, 2, 0, AnimWalkOps())) << "cut to a tic";
	EXPECT_EQ(4, ComputeMsSpawnStay(1, 4, 0, 3, 5, AnimWalkOps())) << "no cut";
	EXPECT_EQ(4, ComputeMsSpawnStay(1, 4, 3, 2, -1, AnimWalkOps())) << "before the first step";
	EXPECT_EQ(4, ComputeMsSpawnStay(1, 4, 3, 2, 10, AnimWalkOps())) << "no stay fits";
	EXPECT_EQ(1, ComputeMsSpawnStay(10, 3, 3, 7, 0, AnimWalkOps())) << "the random state itself";
	EXPECT_EQ(3, ComputeMsSpawnStay(10, 3, 3, 4, 2, AnimWalkOps())) << "past a random state";
	EXPECT_EQ(3, ComputeMsSpawnStay(13, 3, 3, 4, 2, AnimWalkOps())) << "past an endless state";
	EXPECT_EQ(2, ComputeMsSpawnStay(4, 2, 3, 1, 5, AnimWalkOps())) << "past the chain's end";
	EXPECT_EQ(4, ComputeMsSpawnStay(1, 4, 0, 5, 1000, AnimWalkOps())) << "a loop past its steps";
	EXPECT_EQ(0, ComputeMsSpawnStay(6, 0, 3, 6, 0, AnimWalkOps())) << "a zero-tic spawn";
	// [Doruk-Aksoy] At speed 2 the spawn's 4 tics last 2 and state 2's 3 last 1.5, so 3 is entered 3 tics on uncut, not 4.
	EXPECT_EQ(2, ComputeMsSpawnStay(1, 2, 1, 3, 3, AnimHalfWalkOps())) << "by time at speed";
	// [Doruk-Aksoy] A 6.33-tic spawn (7 whole) hands its half-tic follower 0.67 of a tic, so 3 is entered 6 tics on at the full stay; by whole tics only a cut one fits.
	EXPECT_EQ(7, ComputeMsSpawnStay(1, 7, 1, 3, 6, AnimSlowSpawnOps())) << "a fraction's carry";
}

// [MGOOOOOO] A replay's first step leaves a zero-tic spawn state, and stands a timed or endless one's tics.
TEST(SnapshotAnim, AReplayLeavesAZeroTicSpawnInItsFirstTic)
{
	EXPECT_EQ(1, ComputeMsReplayTics(0));
	EXPECT_EQ(1, ComputeMsReplayTics(1));
	EXPECT_EQ(20, ComputeMsReplayTics(20));
	EXPECT_EQ(-1, ComputeMsReplayTics(-1));
	EXPECT_EQ(1, ComputeMsReplayTics(4, 3)) << "less a random start's cut";
	EXPECT_EQ(1, ComputeMsReplayTics(2, 3));
	EXPECT_EQ(-1, ComputeMsReplayTics(-1, 3)) << "an endless stay takes none";
}

// [MGOOOOOO] A NoDelay frame that loops to itself runs again a stay after the tic its ring dates it by, whatever a random start took off that stay, and its own record is that run.
TEST(SnapshotAnim, ANoDelayFramesFirstLapIsAStayAfterItsEntry)
{
	const int first = 100;
	for (int stay = 2; stay <= 4; ++stay)
	{
		for (int cut = 0; cut < stay; ++cut)
		{
			const int entry = ComputeMsFirstEntry(first, cut), lap = first + ComputeMsReplayTics(stay, cut) - 1;
			EXPECT_EQ(stay, lap - entry) << stay << " tics cut by " << cut;
			EXPECT_GT(lap - entry, ComputeMsRunSlack(stay));
			if (lap > first)
				EXPECT_LE(first - entry, ComputeMsRunSlack(stay)) << "its spawn's own record";
		}
	}
}

// [MGOOOOOO] The states of a lap: 1 and 2 go round each tic, 3 on itself, 4 leads there, 5 is random, 6 to 7 end, 8 stops in a zero-tic loop, 9 and 10 go round in two, 12 and 13 in the parts of a tic given, and 14 through one that never ends.
namespace {
static const AnimWalkInfo animtest_Laps[] = { { 0, 0, 0, false, false },
	{ 2, 1, 0, false, false }, { 1, 0, 0, false, false }, { 3, 1, 0, false, false }, { 2, 1, 0, false, false },
	{ 5, 1, 2, false, false }, { 7, 1, 0, false, false }, { 0, 0, 0, false, false }, { 11, 1, 0, false, false },
	{ 10, 1, 0, false, false }, { 9, 1, 0, false, false }, { 11, 0, 0, false, false },
	{ 13, 0, 0, false, false }, { 12, 0, 0, false, false }, { 15, 1, 0, false, false }, { 14, -1, 0, false, false } };
struct AnimBackOps
{
	int part, carry;
	int Next(int s) const { return animtest_Laps[s].next; }
	int Range(int s) const { return animtest_Laps[s].range; }
	int Rests(int s)
	{
		const int64_t raw = ((s == 12) || (s == 13)) ? part : (int64_t)animtest_Laps[s].tics * 65536;
		const zx::subtic::FrameTics ft = zx::subtic::ComputeFrameTics(raw, zx::subtic::kOne, carry);
		carry = ft.carry;
		return ft.tics;
	}
};
}

TEST(SnapshotAnim, ALoopIsBackInItsStateOnTheNextTicWhereItsPartsFit)
{
	EXPECT_TRUE(ComputeMsBackNextTic(1, AnimBackOps())) << "through a zero-tic state";
	EXPECT_TRUE(ComputeMsBackNextTic(3, AnimBackOps())) << "on itself";
	EXPECT_FALSE(ComputeMsBackNextTic(0, AnimBackOps())) << "no state";
	EXPECT_FALSE(ComputeMsBackNextTic(4, AnimBackOps())) << "one that leads to a loop";
	EXPECT_FALSE(ComputeMsBackNextTic(5, AnimBackOps())) << "a random one";
	EXPECT_FALSE(ComputeMsBackNextTic(6, AnimBackOps())) << "one that ends";
	EXPECT_FALSE(ComputeMsBackNextTic(8, AnimBackOps())) << "a zero-tic loop's bound";
	EXPECT_FALSE(ComputeMsBackNextTic(9, AnimBackOps())) << "a loop of two";
	EXPECT_FALSE(ComputeMsBackNextTic(14, AnimBackOps())) << "through one that never ends";
}

// [MGOOOOOO] By the time a loop of parts of a tic is entered with: a lap of 1.2 tics is back on the next one now and then, a lap of 1.8 is not from a full tic on.
TEST(SnapshotAnim, ALoopOfPartsOfATicIsBackByTheTimeItWasEnteredWith)
{
	const int tenth = 6554;
	EXPECT_TRUE(ComputeMsBackNextTic(12, AnimBackOps{ 5 * tenth, 5 * tenth })) << "two halves of a tic";
	EXPECT_TRUE(ComputeMsBackNextTic(12, AnimBackOps{ 3 * tenth, 7 * tenth })) << "first passed, and again in its own tic";
	EXPECT_TRUE(ComputeMsBackNextTic(12, AnimBackOps{ 6 * tenth, 4 * tenth }));
	EXPECT_FALSE(ComputeMsBackNextTic(12, AnimBackOps{ 6 * tenth, 0 })) << "its next state rests over that tic";
	EXPECT_FALSE(ComputeMsBackNextTic(12, AnimBackOps{ 9 * tenth, tenth }));
}

// [MGOOOOOO] A state a loop of parts of a tic entered twice on one tic has two runs there, and none on the tics about it.
TEST(SnapshotAnim, TheRunsOfOneTicAreCounted)
{
	SnapMsRing<int> ring;
	memset(&ring, 0, sizeof(ring));
	EXPECT_EQ(0, ComputeMsRunsOn(ring, 2, 50));
	ComputeMsPush(ring, 2, 10, 49, true, 100);
	ComputeMsPush(ring, 1, 10, 50, false, 900);
	ComputeMsPush(ring, 2, 10, 50, true, 600);
	ComputeMsPush(ring, 1, 10, 50, false, 300);
	ComputeMsPush(ring, 2, 10, 50, true, 100);
	EXPECT_EQ(2, ComputeMsRunsOn(ring, 2, 50));
	EXPECT_EQ(1, ComputeMsRunsOn(ring, 2, 49));
	EXPECT_EQ(0, ComputeMsRunsOn(ring, 2, 51));
	EXPECT_EQ(0, ComputeMsRunsOn(ring, 1, 50)) << "entered, but not run";
}

// [MGOOOOOO] A first pass entered at its place in its tic leaves the loop's second pass of that tic to run, once.
TEST(SnapshotAnim, ALeadInsPassLeavesTheLoopsNextOneOfItsTic)
{
	SnapMsRing<int> ring;
	SnapMsReplay<int> replay;
	memset(&ring, 0, sizeof(ring));
	memset(&replay, 0, sizeof(replay));
	ComputeMsPush(ring, 2, 10, 50, true, 45875);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 2, 50, 0, 45875)) << "the pass it ran";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 2, 50, 0, 6553)) << "the next one";
	ComputeMsPush(ring, 2, 10, 50, true, 6553);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 2, 50, 0, 6553));
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 2, 50, 0, 45875));
}

// [Kaori-Chani] A walk lands inside the state its tics reach, round a loop, or stays put.
TEST(SnapshotAnim, AWalkLandsWhereItsTicsReach)
{
	int flags = -1;
	EXPECT_EQ(1, ComputeWalkChain(1, 2, 1, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
	EXPECT_EQ(2, ComputeWalkChain(1, 2, 2, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(3, ComputeWalkChain(1, 2, 5, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(1, ComputeWalkChain(1, 2, 10, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(1, ComputeWalkChain(1, 2, -3, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
}

// [Doruk-Aksoy] A walk that enters a fractional state says so, as whole tics cannot time it; one that stays short of it does not.
TEST(SnapshotAnim, AWalkCrossingAFractionSaysSo)
{
	int flags = -1;
	EXPECT_EQ(15, ComputeWalkChain(14, 2, 2, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(SNAP_WALK_SUBTIC, flags);
	EXPECT_EQ(14, ComputeWalkChain(14, 2, 1, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
}

// [Kaori-Chani] A chain's end lands nowhere, a held state holds, a zero-tic loop hits the bound,
// and no state walks nowhere.
TEST(SnapshotAnim, AWalkStopsAtAnEndAHoldOrTheBound)
{
	int flags = -1;
	EXPECT_EQ(0, ComputeWalkChain(4, 2, 2, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
	EXPECT_EQ(5, ComputeWalkChain(5, -1, 9, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(SNAP_WALK_HELD, flags);
	EXPECT_EQ(6, ComputeWalkChain(6, 0, 1, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(SNAP_WALK_CAPPED, flags);
	EXPECT_EQ(0, ComputeWalkChain(0, 3, 9, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
}

// [Kaori-Chani] The reach walks the default chain within its budget, an end or a hold reaching only
// itself, a draw reaching what it lands on, and a zero-tic loop nothing.
TEST(SnapshotAnim, AReachWalksTheChainWithinItsBudget)
{
	const AnimReachOps ops = { 0 };
	EXPECT_TRUE(ComputeMsReaches(1, 0, 2, 0, ops)) << "the next state";
	EXPECT_TRUE(ComputeMsReaches(1, 0, 3, 4, ops)) << "past 2's 3 tics";
	EXPECT_FALSE(ComputeMsReaches(1, 0, 3, 2, ops)) << "2's tics past the budget";
	EXPECT_FALSE(ComputeMsReaches(1, 4, 2, 3, ops)) << "its tics left past the budget";
	EXPECT_FALSE(ComputeMsReaches(0, 0, 1, 8, ops)) << "no state";
	EXPECT_FALSE(ComputeMsReaches(1, -1, 2, 8, ops)) << "no tics left to count";
	EXPECT_FALSE(ComputeMsReaches(4, 0, 1, 8, ops)) << "the chain ends";
	EXPECT_FALSE(ComputeMsReaches(4, 0, 0, 8, ops)) << "an end is no state";
	EXPECT_TRUE(ComputeMsReaches(13, 0, 5, 8, ops)) << "the hold it is after";
	EXPECT_FALSE(ComputeMsReaches(13, 0, 1, 8, ops)) << "a hold it is not after";
	EXPECT_FALSE(ComputeMsReaches(6, 0, 1, 8, ops)) << "a zero-tic loop";
	const AnimReachOps draws = { 2 };
	EXPECT_TRUE(ComputeMsReaches(1, 0, 9, 8, draws)) << "2's draw lands on it";
}

// [Doruk-Aksoy] The walk's states for the death test, `dies` the one whose action is A_Die.
namespace {
struct AnimDieOps
{
	int dies;
	int Next(int s) const { return animtest_Walks[s].next; }
	bool Timed(int s) const { return (animtest_Walks[s].tics != 0) || (animtest_Walks[s].range != 0); }
	bool Dies(int s) const { return s == dies; }
};
}

// [Doruk-Aksoy] A mirror holds leaving a state that calls A_Die, or for a zero-tic A_Die SetState would pass, and walks on elsewhere.
TEST(SnapshotAnim, AMirrorHoldsBeforeWalkingPastAServerDeath)
{
	EXPECT_TRUE(ComputeMsDiesBefore(2, 3, AnimDieOps{ 2 })) << "leaving the state that called it";
	EXPECT_FALSE(ComputeMsDiesBefore(2, 3, AnimDieOps{ 3 })) << "entering a timed one, whose frame it shows";
	EXPECT_TRUE(ComputeMsDiesBefore(1, 6, AnimDieOps{ 6 })) << "a zero-tic one SetState would pass";
	EXPECT_FALSE(ComputeMsDiesBefore(1, 6, AnimDieOps{ 0 })) << "a zero-tic loop with none, at the bound";
	EXPECT_FALSE(ComputeMsDiesBefore(4, 0, AnimDieOps{ 1 })) << "the chain's end";
	EXPECT_FALSE(ComputeMsDiesBefore(0, 2, AnimDieOps{ 0 })) << "no state, its own nothing";
	EXPECT_FALSE(ComputeMsDiesBefore(1, 7, AnimDieOps{ 4 })) << "past a random state, which is timed";
}

// [Doruk-Aksoy] A_Die kills only an actor P_DamageMobj reaches DMG_FORCED for, so a mirror holds for no other.
TEST(SnapshotAnim, OnlyAnActorADieCanKillHoldsForItsDeath)
{
	EXPECT_TRUE(ComputeMsCouldDie(true, false, 100, false)) << "shootable and alive";
	EXPECT_TRUE(ComputeMsCouldDie(false, true, 1, false)) << "vulnerable though not shootable";
	EXPECT_FALSE(ComputeMsCouldDie(false, false, 100, false)) << "neither, as a decoration calling A_Die";
	EXPECT_FALSE(ComputeMsCouldDie(true, true, 0, false)) << "already dead";
	EXPECT_FALSE(ComputeMsCouldDie(true, false, -5, false)) << "below zero";
	EXPECT_FALSE(ComputeMsCouldDie(true, true, 100, true)) << "spectral, as A_Die passes no inflictor";
}

// [Doruk-Aksoy] The walk's states for the branching reach, each of up to two draws jumping to its own target.
namespace {
struct AnimBranchOps
{
	int drawAt, target, drawAt2, target2;
	int Next(int s) const { return animtest_Walks[s].next; }
	int Tics(int s) const { return animtest_Walks[s].tics; }
	bool Timed(int s) const { return (animtest_Walks[s].tics != 0) || (animtest_Walks[s].range != 0); }
	int Targets(int s, int *out, int max) const
	{
		int n = 0;
		if ((s == drawAt) && (n < max)) out[n++] = target;
		if ((s == drawAt2) && (n < max)) out[n++] = target2;
		return n;
	}
};
}

// [Doruk-Aksoy] A branching reach walks the chain as the plain one does, and into a synced draw's target on the draw's tic.
TEST(SnapshotAnim, ABranchingReachFollowsADrawsTargetOnItsTic)
{
	const AnimBranchOps none = { -1, 0, -1, 0 };
	EXPECT_TRUE(ComputeMsReachesBranching(1, 0, 3, 4, none)) << "past 2's 3 tics";
	EXPECT_FALSE(ComputeMsReachesBranching(1, 0, 3, 2, none)) << "2's tics past the budget";
	EXPECT_FALSE(ComputeMsReachesBranching(0, 0, 1, 8, none)) << "no state";
	EXPECT_FALSE(ComputeMsReachesBranching(1, -1, 2, 8, none)) << "no tics left to count";
	EXPECT_FALSE(ComputeMsReachesBranching(4, 0, 1, 8, none)) << "the chain ends";
	EXPECT_TRUE(ComputeMsReachesBranching(13, 0, 5, 8, none)) << "the hold it is after";
	EXPECT_FALSE(ComputeMsReachesBranching(13, 0, 1, 8, none)) << "a hold it is not after";
	EXPECT_FALSE(ComputeMsReachesBranching(6, 0, 1, 8, none)) << "a zero-tic loop";
	EXPECT_FALSE(ComputeMsReachesBranching(1, 0, 8, 8, none)) << "a branch no draw takes";
	// [Doruk-Aksoy] 2's draw jumps to 11, a tic before 8, the way a mirror's A_Jump at a round's start leaves the chain.
	const AnimBranchOps draw = { 2, 11, -1, 0 };
	EXPECT_TRUE(ComputeMsReachesBranching(1, 0, 11, 0, draw)) << "the target, on the draw's tic";
	EXPECT_TRUE(ComputeMsReachesBranching(1, 0, 8, 1, draw)) << "past the target's tic";
	EXPECT_FALSE(ComputeMsReachesBranching(1, 0, 8, 0, draw)) << "the target's tic past the budget";
	EXPECT_TRUE(ComputeMsReachesBranching(1, 0, 3, 4, draw)) << "a draw that picks no jump";
	const AnimBranchOps late = { 3, 11, -1, 0 };
	EXPECT_FALSE(ComputeMsReachesBranching(1, 0, 11, 2, late)) << "a draw entered past the budget";
	EXPECT_TRUE(ComputeMsReachesBranching(1, 0, 11, 3, late)) << "a draw entered within it";
	// [Doruk-Aksoy] 11's own draw, at depth two, reaches 13's target 5, a hold.
	const AnimBranchOps nested = { 2, 11, 11, 13 };
	EXPECT_TRUE(ComputeMsReachesBranching(1, 0, 5, 8, nested)) << "a draw inside a draw's branch";
	EXPECT_FALSE(ComputeMsReachesBranching(1, 0, 10, 8, nested)) << "nothing leads to it";
}

// [MGOOOOOO] A state's shortest stay counts what a synced draw on its zero-tic chain may jump to, so a loop the jump shortens is not taken for a repeat.
TEST(SnapshotAnim, AShortestStayCountsADrawsTargets)
{
	const AnimBranchOps none = { -1, 0, -1, 0 };
	int steps = 0;
	EXPECT_EQ(3, ComputeMsFirstStay(2, 99, none, SNAP_MS_BRANCH_DEPTH, steps)) << "a timed state's own";
	EXPECT_EQ(2, ComputeMsFirstStay(2, 2, none, SNAP_MS_BRANCH_DEPTH, steps)) << "a shorter one already found";
	EXPECT_EQ(SNAP_MS_FOREVER, ComputeMsFirstStay(5, 0x7fffffff, none, SNAP_MS_BRANCH_DEPTH, steps)) << "a state that never ends";
	EXPECT_EQ(99, ComputeMsFirstStay(0, 99, none, SNAP_MS_BRANCH_DEPTH, steps)) << "no state";
	// [MGOOOOOO] 6 is a zero-tic state that leads to itself, whose draw jumps to 4, of 2 tics.
	const AnimBranchOps draw = { 6, 4, -1, 0 };
	steps = 0;
	EXPECT_EQ(2, ComputeMsFirstStay(6, 99, draw, SNAP_MS_BRANCH_DEPTH, steps)) << "the draw's target";
	steps = 0;
	EXPECT_EQ(99, ComputeMsFirstStay(6, 99, draw, 0, steps)) << "no draws deep";
	EXPECT_GE(steps, 64) << "a zero-tic loop ends at the steps";
}

// [MGOOOOOO] The states a mirror behind enters on its way to a record's, by the chain or into a synced draw's target, and none where nothing leads there.
TEST(SnapshotAnim, APathToARecordsStateFollowsTheDrawThatLeadsThere)
{
	const AnimBranchOps none = { -1, 0, -1, 0 };
	int path[100], steps = 0;
	bool jumped[100];
	ASSERT_EQ(2, ComputeMsPath(2, 0, 1, 8, none, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 16)) << "2 and 3, 8 tics of them";
	EXPECT_EQ(2, path[0]);
	EXPECT_EQ(3, path[1]);
	steps = 0;
	EXPECT_EQ(0, ComputeMsPath(3, 0, 3, 8, none, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 16)) << "there already";
	EXPECT_EQ(-1, ComputeMsPath(2, 0, 1, 7, none, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 16)) << "a tic past the budget";
	steps = 0;
	EXPECT_EQ(-1, ComputeMsPath(2, 0, 1, 8, none, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 1)) << "more states than fit";
	steps = 0;
	EXPECT_EQ(-1, ComputeMsPath(4, 0, 1, 99, none, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 16)) << "the chain ends";
	steps = 0;
	EXPECT_EQ(-1, ComputeMsPath(5, 0, 1, 99, none, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 16)) << "a state that never ends";
	steps = 0;
	EXPECT_EQ(-1, ComputeMsPath(6, 0, 1, 99, none, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 100)) << "a zero-tic loop";
	EXPECT_GE(steps, 64) << "ends at the steps";
	// [MGOOOOOO] 1's draw goes to 4, which leads nowhere, and 2's to 11.
	const AnimBranchOps draws = { 1, 4, 2, 11 };
	steps = 0;
	ASSERT_EQ(2, ComputeMsPath(1, 0, 11, 8, draws, SNAP_MS_BRANCH_DEPTH, steps, path, jumped, 0, 16)) << "back out of 4 and on by the chain";
	EXPECT_EQ(1, path[0]);
	EXPECT_EQ(2, path[1]);
	EXPECT_FALSE(jumped[0]) << "its own draw led nowhere";
	EXPECT_TRUE(jumped[1]);
	steps = 0;
	EXPECT_EQ(-1, ComputeMsPath(1, 0, 11, 8, draws, 0, steps, path, jumped, 0, 16)) << "no draws deep";
}

// [Doruk-Aksoy] The draws deep a branching reach follows end its branching, and a zero-tic loop of draws ends at the steps.
TEST(SnapshotAnim, ABranchingReachStopsAtItsDepthAndSteps)
{
	const AnimBranchOps chain = { 2, 11, 11, 13 };
	int steps = 0;
	EXPECT_FALSE(ComputeMsBranchWalk(2, 0, 11, 8, chain, 0, steps)) << "no draws deep";
	steps = 0;
	EXPECT_TRUE(ComputeMsBranchWalk(2, 0, 11, 8, chain, 1, steps)) << "one draw deep";
	steps = 0;
	EXPECT_FALSE(ComputeMsBranchWalk(2, 0, 5, 8, chain, 1, steps)) << "the second draw past the depth";
	const AnimBranchOps loop = { 6, 6, -1, 0 };
	steps = 0;
	EXPECT_FALSE(ComputeMsBranchWalk(6, 0, 1, 8, loop, SNAP_MS_BRANCH_DEPTH, steps));
	EXPECT_GE(steps, 64) << "a draw into itself at zero tics";
	const AnimBranchOps wide = { 2, 11, 2, 12 };
	int out[1];
	EXPECT_EQ(1, wide.Targets(2, out, 1)) << "the targets kept under the room";
}

// [Doruk-Aksoy] A frozen monster's loop as DECORATE writes it: 1's 4 tics, zero-tic 2 and 3, and 4, whose jump names 1 or falls to 5; 10 is a zero-tic frame leading 1, and 20 loops on itself at zero tics, after 19's 1 tic.
namespace {
struct AnimLoopOps
{
	int jumpAt, target, target2;
	int Next(int s) const { return ((s >= 1) && (s <= 4)) ? s + 1 : ((s == 10) ? 1 : (((s == 19) || (s == 20)) ? 20 : 0)); }
	int Tics(int s) const { return (s == 1) ? 4 : (((s == 4) || (s == 5) || (s == 19)) ? 1 : 0); }
	bool Timed(int s) const { return Tics(s) != 0; }
	int Targets(int s, int *out, int max) const
	{
		int n = 0;
		if ((s == jumpAt) && (n < max)) out[n++] = target;
		if ((s == jumpAt) && (target2 != 0) && (n < max)) out[n++] = target2;
		return n;
	}
};
}

// [Doruk-Aksoy] A loop closed by a jump has a lap, the jump taken on its frame's entry, so an entry a lap back is another visit.
TEST(SnapshotAnim, ALoopClosedByAJumpReachesItselfInItsLap)
{
	const AnimLoopOps loop = { 4, 1, 0 };
	EXPECT_FALSE(ComputeMsReachesBranching(1, loop.Tics(1), 1, 3, loop)) << "under a lap";
	EXPECT_TRUE(ComputeMsReachesBranching(1, loop.Tics(1), 1, 4, loop)) << "the jump's own tic is not stood";
	const AnimLoopOps none = { -1, 0, 0 };
	EXPECT_FALSE(ComputeMsReachesBranching(1, none.Tics(1), 1, 40, none)) << "no jump, no lap";
}

// [Kaori-Chani] AnimLoopOps for the ways: no draw told, and a jump on along its chain no branch.
namespace {
struct AnimWayOps : AnimLoopOps
{
	int drawAt, drawTo;		// [Kaori-Chani] a frame whose draw is told, and where it goes, 0 for on
	AnimWayOps(int at, int to, int to2, int draws = -1, int goes = 0)
	{
		jumpAt = at;
		target = to;
		target2 = to2;
		drawAt = draws;
		drawTo = goes;
	}
	bool Follows(int s, int t) const
	{
		for (int p = Next(s), n = 0; (p != 0) && (n < 8); p = Next(p), ++n)
		{
			if (p == t)
				return true;
			if (Timed(p))
				return false;
		}
		return false;
	}
	bool Draw(int s, int & call, int & to) const
	{
		if (s != drawAt)
			return false;
		++call;
		to = drawTo;
		return true;
	}
};
// [Kaori-Chani] The frames shared by the ways from s to t, -1 for no way.
int AnimWays(int s, int t, const AnimWayOps & ops, SnapMsWays<int> & out, int told = 0)
{
	return ComputeMsWays(&s, 1, t, told, ops, out) ? out.n : -1;
}
}

// [Doruk-Aksoy] A jump's path is every frame its server ran that tic: the zero-tic ones before it, its own, and those leading its target.
TEST(SnapshotAnim, AJumpsWayIsTheFramesItsServerRanThatTic)
{
	SnapMsWays<int> w;
	const AnimWayOps loop(4, 1, 0);
	ASSERT_EQ(3, AnimWays(2, 1, loop, w));
	EXPECT_EQ(2, w.shared[0]);
	EXPECT_EQ(3, w.shared[1]);
	EXPECT_EQ(4, w.shared[2]) << "the jump's own frame, which a block may spawn in";
	EXPECT_TRUE(w.bJumps);
	const AnimWayOps led(4, 5, 10);
	ASSERT_EQ(4, AnimWays(2, 1, led, w)) << "its second target, the first landing elsewhere";
	EXPECT_EQ(10, w.shared[3]) << "the zero-tic frame leading the target";
	EXPECT_EQ(0, AnimWays(1, 1, loop, w)) << "already there";
	EXPECT_FALSE(w.bJumps);
	EXPECT_EQ(-1, AnimWays(2, 5, loop, w)) << "a timed jump frame ends the tic";
	EXPECT_EQ(1, AnimWays(3, 4, loop, w)) << "the chain itself lands there";
	EXPECT_FALSE(w.bJumps);
	EXPECT_EQ(-1, AnimWays(5, 1, loop, w)) << "a timed frame naming no jump";
	EXPECT_EQ(-1, AnimWays(0, 1, loop, w)) << "no state";
	EXPECT_EQ(-1, AnimWays(20, 1, loop, w)) << "a zero-tic loop";
	EXPECT_FALSE(w.bLost);
}

// [Kaori-Chani] A Death's first tic: 1 names 3, else 2 follows; both lead to 4, whose jump lands on
// 5, timed. 100 up is a zero-tic chain with no end, 60 to 80 one whose frames each name two, and
// 40 a zero-tic frame that follows itself.
namespace {
struct AnimDeathOps
{
	int drawn;		// [Kaori-Chani] 1's draw: -1 untold, else where it goes, 0 for on
	int drawn2;		// [Kaori-Chani] 2's as well
	int Next(int s) const
	{
		if ((s == 2) || (s == 3))
			return 4;
		return (s == 1) ? 2 : ((s >= 60) ? s + 1 : ((s == 40) ? s : 0));
	}
	bool Timed(int s) const { return (s == 5) || (s == 6); }
	int Targets(int s, int * out, int) const
	{
		if ((s >= 60) && (s < 80))
		{
			out[0] = s + 1;
			out[1] = s + 1;
			return 2;
		}
		out[0] = (s == 1) ? 3 : 5;
		return ((s == 1) || (s == 4)) ? 1 : 0;
	}
	bool Follows(int s, int t) const { return (s == 2) && (t == 4); }
	bool Draw(int s, int & call, int & to) const
	{
		const int is = (s == 1) ? drawn : ((s == 2) ? drawn2 : -1);
		if (is < 0)
			return false;
		++call;
		to = is;
		return true;
	}
};
}

// [Kaori-Chani] Two ways to one state share the frames both ran, unless a draw or the head told
// says which it was; a draw that rules out every way is not believed.
TEST(SnapshotAnim, WaysThatCantBeToldApartShareTheirFrames)
{
	SnapMsWays<int> w;
	const int from = 1;
	const AnimDeathOps untold = { -1, -1 };
	ASSERT_TRUE(ComputeMsWays(&from, 1, 5, 0, untold, w));
	EXPECT_EQ(2, w.ways);
	ASSERT_EQ(2, w.n);
	EXPECT_EQ(1, w.shared[0]);
	EXPECT_EQ(4, w.shared[1]) << "neither 2 nor 3, which one way each ran";
	const AnimDeathOps on = { 0, -1 }, jumps = { 3, -1 }, wrong = { 3, 6 }, never = { 6, -1 };
	ASSERT_TRUE(ComputeMsWays(&from, 1, 5, 0, on, w));
	ASSERT_EQ(3, w.n);
	EXPECT_EQ(2, w.shared[1]) << "drawn on";
	ASSERT_TRUE(ComputeMsWays(&from, 1, 5, 0, jumps, w));
	EXPECT_EQ(1, w.ways);
	EXPECT_EQ(3, w.shared[1]) << "drawn to its jump";
	ASSERT_TRUE(ComputeMsWays(&from, 1, 5, 0, wrong, w));
	EXPECT_EQ(3, w.shared[1]) << "the draw of a frame it never passed";
	ASSERT_TRUE(ComputeMsWays(&from, 1, 5, 0, never, w));
	EXPECT_EQ(2, w.ways) << "a draw that leads nowhere near it";
	ASSERT_TRUE(ComputeMsWays(&from, 1, 4, 3, untold, w));
	EXPECT_EQ(1, w.ways) << "the head told is the jump's target";
	EXPECT_EQ(3, w.shared[1]);
	ASSERT_TRUE(ComputeMsWays(&from, 1, 4, 1, untold, w));
	EXPECT_EQ(2, w.shared[1]) << "or still the first state, so no jump was taken";
	EXPECT_FALSE(ComputeMsWays(&from, 1, 4, 9, untold, w)) << "a head no way has";
	const int two[2] = { 2, 3 };
	ASSERT_TRUE(ComputeMsWays(two, 2, 5, 0, untold, w));
	ASSERT_EQ(1, w.n) << "two entries it may have begun at";
	EXPECT_EQ(4, w.shared[0]);
}

// [Kaori-Chani] A way past the room, or more of them than the steps, is given up on, not cut short.
TEST(SnapshotAnim, WaysTooLongOrTooManyAreNone)
{
	SnapMsWays<int> w;
	const AnimDeathOps ops = { -1, -1 };
	const int endless = 100, forks = 60, loops = 40;
	EXPECT_FALSE(ComputeMsWays(&endless, 1, 5, 0, ops, w));
	EXPECT_TRUE(w.bLost);
	EXPECT_TRUE(ComputeMsWays(&endless, 1, 100 + SNAP_MS_WAY, 0, ops, w)) << "the longest one";
	EXPECT_EQ(SNAP_MS_WAY, w.n);
	EXPECT_FALSE(ComputeMsWays(&forks, 1, 80, 0, ops, w)) << "three ways on at each of 20 frames";
	EXPECT_TRUE(w.bLost);
	EXPECT_FALSE(ComputeMsWays(&loops, 1, 5, 0, ops, w));
	EXPECT_FALSE(w.bLost) << "a loop is no way, not one given up on";
}

// [Doruk-Aksoy] A jump's path starts at the state the ring left on the record's entry, though the mirror walked on into a long frame since, or stands in it still.
TEST(SnapshotAnim, ARingsPathStartsAtTheStateItLeftOnTheEntry)
{
	int out[SNAP_MS_WAY];
	const AnimWayOps loop(4, 1, 0);
	const auto raw = [](int from, int to) { return to - from; };
	SnapMsRing<int> ring;
	ring.head = ring.count = 0;
	EXPECT_EQ(-1, ComputeMsRingPath(ring, 104, 104, 1, 0, loop, raw, out)) << "an empty ring";
	ComputeMsPush(ring, 1, 100, 100, true);
	int ways = 0;
	ASSERT_EQ(3, ComputeMsRingPath(ring, 104, 104, 1, 0, loop, raw, out, &ways)) << "standing in it";
	EXPECT_EQ(2, out[0]);
	EXPECT_EQ(1, ways) << "the one it can have gone";
	EXPECT_EQ(3, ComputeMsRingPath(ring, 108, 104, 1, 0, loop, raw, out)) << "its stay the slack long";
	EXPECT_EQ(-1, ComputeMsRingPath(ring, 109, 104, 1, 0, loop, raw, out)) << "its stay past the slack";
	EXPECT_EQ(3, ComputeMsRingPath(ring, 100, 104, 1, 0, loop, raw, out)) << "its stay the slack short";
	EXPECT_EQ(-1, ComputeMsRingPath(ring, 99, 104, 1, 0, loop, raw, out)) << "left long before";
	ComputeMsPush(ring, 2, 104, 104, true);
	ComputeMsPush(ring, 3, 104, 104, true);
	ComputeMsPush(ring, 4, 104, 104, true);
	ComputeMsPush(ring, 5, 105, 105, true);
	EXPECT_EQ(0, ComputeMsRingPath(ring, 0x7fffffff, 105, 1, 0, loop, raw, out)) << "ran each a tic before the entry, on its own walk";
	ring.e[(ring.head + SNAP_MS_RING - 2) % SNAP_MS_RING].ran = false;
	ASSERT_EQ(1, ComputeMsRingPath(ring, 0x7fffffff, 104, 1, 0, loop, raw, out)) << "walked on to a rest past one it did not run";
	EXPECT_EQ(3, out[0]);
	EXPECT_EQ(-1, ComputeMsRingPath(ring, 0x7fffffff, 112, 1, 0, loop, raw, out)) << "left a lap before";
	const auto thawed = [](int from, int to) { return to - from - (((from <= 105) && (to > 105)) ? 160 : 0); };
	EXPECT_EQ(1, ComputeMsRingPath(ring, 0x7fffffff, 264, 1, 0, loop, thawed, out)) << "left as a freezer stopped it";
	const AnimWayOps none(-1, 0, 0);
	EXPECT_EQ(-1, ComputeMsRingPath(ring, 0x7fffffff, 104, 1, 0, none, raw, out)) << "no jump on the way";
}

// [Kaori-Chani] Two jumps to one label, 1's by 2 and 3 and 4's by 5 and 3, a tic apart; 3 names 9.
namespace {
struct AnimTwoJumpOps : AnimWayOps
{
	AnimTwoJumpOps() : AnimWayOps(3, 9, 0) {}
	int Next(int s) const
	{
		if ((s == 2) || (s == 5))
			return 3;
		return ((s == 1) || (s == 4)) ? s + 1 : 0;
	}
	bool Timed(int s) const { return (s == 1) || (s == 4) || (s == 9); }
};
}

// [Kaori-Chani] The state left on the record's own tic is where the jump began; with none, only the
// frames every one that fits has are run, and one alone gives its own as before.
TEST(SnapshotAnim, ARingsPathPrefersTheStateLeftOnTheRecordsOwnTic)
{
	int out[SNAP_MS_WAY];
	const AnimTwoJumpOps two;
	const auto raw = [](int from, int to) { return to - from; };
	SnapMsRing<int> ring;
	ring.head = ring.count = 0;
	ComputeMsPush(ring, 1, 90, 90, true);
	ComputeMsPush(ring, 4, 104, 104, false);
	ASSERT_EQ(2, ComputeMsRingPath(ring, 105, 104, 9, 0, two, raw, out)) << "the first jump's tic";
	EXPECT_EQ(2, out[0]) << "not 5, which the newer state leads to";
	EXPECT_EQ(3, out[1]);
	ASSERT_EQ(2, ComputeMsRingPath(ring, 105, 105, 9, 0, two, raw, out)) << "the second jump's";
	EXPECT_EQ(5, out[0]);
	int ways = 0;
	ASSERT_EQ(1, ComputeMsRingPath(ring, 105, 106, 9, 0, two, raw, out, &ways)) << "neither's";
	EXPECT_EQ(3, out[0]) << "the frame both have";
	EXPECT_EQ(2, ways) << "all of neither's way";
	ComputeMsRingPath(ring, 105, 105, 9, 0, two, raw, out, &ways);
	EXPECT_EQ(1, ways) << "the whole of the one it left";
	ASSERT_EQ(2, ComputeMsRingPath(ring, 105, 109, 9, 0, two, raw, out)) << "one in the slack";
	EXPECT_EQ(5, out[0]);
	ComputeMsPush(ring, 3, 105, 105, true);
	EXPECT_EQ(1, ComputeMsRingPath(ring, 0x7fffffff, 105, 9, 0, two, raw, out)) << "3 ran since";
	EXPECT_EQ(0, ComputeMsRingPath(ring, 0x7fffffff, 106, 9, 0, two, raw, out)) << "it ran";
	const AnimWayOps loop(4, 1, 0);
	ring.head = ring.count = 0;
	ComputeMsPush(ring, 1, 100, 100, true);
	ComputeMsPush(ring, 2, 101, 101, true);
	ComputeMsPush(ring, 1, 102, 102, true);
	EXPECT_EQ(3, ComputeMsRingPath(ring, 103, 104, 1, 0, loop, raw, out)) << "one state, not two";
}

// [Kaori-Chani] A loop of 1, timed, with zero-tic 2 and 3, whose jumps close it or leave for 5; 10
// leads to 11, which names itself.
namespace {
struct AnimLapOps
{
	int tic;
	int stay1;		// [Kaori-Chani] 1's tics, 0 for none to be told
	int drawTic;	// [Kaori-Chani] the tic 3's draw is told on, -1 for never
	int drawTo;
	int Next(int s) const { return ((s == 1) || (s == 10)) ? s + 1 : ((s == 2) ? 3 : 0); }
	bool Timed(int s) const { return (s == 1) || (s == 5) || (s == 6); }
	int Stay(int s) const { return (s == 1) ? stay1 : 2; }
	int Targets(int s, int * out, int) const
	{
		if (s == 3)
		{
			out[0] = 1;
			out[1] = 5;
			return 2;
		}
		out[0] = 11;
		return (s == 11) ? 1 : 0;
	}
	bool Draw(int s, int &, int & to) const
	{
		if ((s != 3) || (tic != drawTic))
			return false;
		to = drawTo;
		return true;
	}
};
// [Kaori-Chani] 2 leads to 5 or names `named`: 3, which comes to 5 as well, or the timed 7; both
// go on to 6.
struct AnimForkOps
{
	int tic;
	int named;
	int Next(int s) const { return (s < 5) ? 5 : ((s != 6) ? 6 : 0); }
	bool Timed(int s) const { return s >= 5; }
	int Stay(int) const { return 2; }
	int Targets(int s, int * out, int) const
	{
		out[0] = named;
		return (s == 2) ? 1 : 0;
	}
	bool Draw(int, int &, int &) const { return false; }
};
}

// [Kaori-Chani] ComputeMsLaps with the steps of a record's first walk.
template <typename Ops>
static int anim_Laps(int next, int leaves, int to, int entryTic, const Ops & ops,
	SnapMsStop<int> * out)
{
	int steps = SNAP_MS_WAY_STEPS;
	return ComputeMsLaps(next, leaves, to, entryTic, ops, steps, out);
}

// [Kaori-Chani] A record laps on names each lap between and its tic, or none where the tics don't
// fit, more ways than one do, or a stay can't be told.
TEST(SnapshotAnim, ALaterLapsRecordTellsTheLapsBetween)
{
	SnapMsStop<int> out[SNAP_MS_RING];
	const AnimLapOps ops = { 0, 2, -1, 0 };
	ASSERT_EQ(2, anim_Laps(2, 100, 1, 104, ops, out));
	EXPECT_EQ(1, out[0].state);
	EXPECT_EQ(100, out[0].tic);
	EXPECT_EQ(1, out[1].state);
	EXPECT_EQ(102, out[1].tic);
	EXPECT_EQ(2, anim_Laps(2, 100, 5, 104, ops, out)) << "out of the loop after two";
	EXPECT_EQ(-1, anim_Laps(2, 100, 1, 100, ops, out)) << "the jump's own tic";
	EXPECT_EQ(-1, anim_Laps(2, 100, 1, 98, ops, out)) << "an earlier lap";
	EXPECT_EQ(-1, anim_Laps(2, 100, 1, 103, ops, out)) << "no whole laps";
	EXPECT_EQ(8, anim_Laps(2, 100, 1, 100 + SNAP_MS_CATCHUP, ops, out));
	EXPECT_EQ(-1, anim_Laps(2, 100, 1, 102 + SNAP_MS_CATCHUP, ops, out)) << "too long ago";
	const AnimLapOps quick = { 0, 1, -1, 0 }, untold = { 0, 0, -1, 0 };
	EXPECT_EQ(SNAP_MS_CATCHUP, anim_Laps(2, 100, 1, 100 + SNAP_MS_CATCHUP, quick, out));
	EXPECT_EQ(-1, anim_Laps(2, 100, 1, 104, untold, out)) << "a random stay";
	const AnimLapOps leaves = { 0, 2, 100, 5 }, stays = { 0, 2, 100, 1 }, falls = { 0, 2, 100, 0 };
	EXPECT_EQ(-1, anim_Laps(2, 100, 1, 104, leaves, out)) << "a draw that left the loop";
	EXPECT_EQ(2, anim_Laps(2, 100, 1, 104, stays, out)) << "one told that went round";
	EXPECT_EQ(-1, anim_Laps(2, 100, 1, 104, falls, out)) << "one told that fell through";
	EXPECT_EQ(-1, anim_Laps(10, 100, 1, 104, ops, out)) << "frames that never end";
	const AnimForkOps fork = { 0, 3 }, apart = { 0, 7 };
	ASSERT_EQ(1, anim_Laps(2, 100, 6, 102, fork, out)) << "two ways past the same stop";
	EXPECT_EQ(5, out[0].state);
	EXPECT_EQ(-1, anim_Laps(2, 100, 6, 102, apart, out)) << "by either of two stops";
}

// [Kaori-Chani] One record's walks share their steps, so no frame that branches much costs more.
TEST(SnapshotAnim, ARecordsLapWalksShareTheirSteps)
{
	SnapMsStop<int> out[SNAP_MS_RING];
	const AnimLapOps ops = { 0, 2, -1, 0 };
	int steps = SNAP_MS_WAY_STEPS;
	ASSERT_EQ(2, ComputeMsLaps(2, 100, 1, 104, ops, steps, out));
	const int cost = SNAP_MS_WAY_STEPS - steps;
	EXPECT_GT(cost, 0);
	steps = 2 * cost;
	EXPECT_EQ(2, ComputeMsLaps(2, 100, 1, 104, ops, steps, out));
	EXPECT_EQ(2, ComputeMsLaps(2, 100, 1, 104, ops, steps, out));
	EXPECT_EQ(0, steps);
	EXPECT_EQ(-1, ComputeMsLaps(2, 100, 1, 104, ops, steps, out));
}

// [Kaori-Chani] A flying missile's frames alone aren't run on its path.
TEST(SnapshotAnim, ARecordsFramesRunOnThePathButAFlyingMissiles)
{
	EXPECT_TRUE(ComputeMsSetOnPath(false, false)) << "one climbing";
	EXPECT_TRUE(ComputeMsSetOnPath(false, true));
	EXPECT_TRUE(ComputeMsSetOnPath(true, true)) << "a missile's Death";
	EXPECT_FALSE(ComputeMsSetOnPath(true, false));
}

// [Doruk-Aksoy] A pass whose first frame no record told is looked for at the labels the ring's own jump frames name, whether the mirror stands before the jump frame, in it, or has walked past it.
TEST(SnapshotAnim, ALoopsHeadsAreWhatItsJumpFramesName)
{
	int out[4];
	const AnimWayOps loop(4, 1, 0), none(-1, 0, 0);
	SnapMsRing<int> ring;
	ring.head = ring.count = 0;
	EXPECT_EQ(0, ComputeMsLoopHeads(ring, loop, out, 4)) << "an empty ring";
	ComputeMsPush(ring, 1, 100, 100, true);
	ASSERT_EQ(1, ComputeMsLoopHeads(ring, loop, out, 4)) << "standing before the jump frame";
	EXPECT_EQ(1, out[0]);
	EXPECT_EQ(0, ComputeMsLoopHeads(ring, none, out, 4)) << "no jump on the way";
	EXPECT_EQ(0, ComputeMsLoopHeads(ring, loop, out, 0)) << "no room";
	ComputeMsPush(ring, 2, 104, 104, true);
	ComputeMsPush(ring, 3, 104, 104, true);
	ComputeMsPush(ring, 4, 104, 104, true);
	ComputeMsPush(ring, 5, 105, 105, true);
	ComputeMsPush(ring, 1, 108, 108, true);
	ASSERT_EQ(1, ComputeMsLoopHeads(ring, loop, out, 4)) << "two passes of one loop";
	EXPECT_EQ(1, out[0]);
	const AnimWayOps either(4, 1, 3);
	ASSERT_EQ(2, ComputeMsLoopHeads(ring, either, out, 4)) << "a frame naming two, each once";
	EXPECT_EQ(1, out[0]);
	EXPECT_EQ(3, out[1]);
	EXPECT_EQ(1, ComputeMsLoopHeads(ring, either, out, 1)) << "room for one of the two";
	const AnimWayOps named(4, 0, 0);
	EXPECT_EQ(0, ComputeMsLoopHeads(ring, named, out, 4)) << "a jump naming no state here";
	ComputeMsPush(ring, 19, 112, 112, true);
	EXPECT_EQ(1, ComputeMsLoopHeads(ring, loop, out, 4)) << "a zero-tic loop is given up on";
}

// [Doruk-Aksoy] A pass began a tic or more before the frame its record told, and not longer ago than a record walks a mirror.
TEST(SnapshotAnim, ALoopsPassBeganBeforeItsRecordsTic)
{
	EXPECT_TRUE(ComputeMsLoopBegan(103, 104));
	EXPECT_FALSE(ComputeMsLoopBegan(104, 104)) << "one tic's frames are the jump path's";
	EXPECT_TRUE(ComputeMsLoopBegan(104 - SNAP_MS_CATCHUP, 104));
	EXPECT_FALSE(ComputeMsLoopBegan(103 - SNAP_MS_CATCHUP, 104)) << "too long ago";
}

// [Doruk-Aksoy] A run within the slack is another pass's only where its loop comes round in the tics since.
TEST(SnapshotAnim, ALoopsLapCutsTheRunSlack)
{
	EXPECT_EQ(2, ComputeMsLappedSlack(4, 97, 100, true)) << "a pass 3 tics back runs";
	EXPECT_EQ(4, ComputeMsLappedSlack(4, 97, 100, false)) << "no lap that short";
	EXPECT_EQ(4, ComputeMsLappedSlack(4, 95, 100, true)) << "past the slack already";
	EXPECT_EQ(4, ComputeMsLappedSlack(4, 100, 100, true)) << "the same tic is the same run";
	EXPECT_EQ(4, ComputeMsLappedSlack(4, SNAP_MS_NORUN, 100, true)) << "never run";
}

// [Doruk-Aksoy] A rest holds against its own pass's event, dated before it, and lets go for a later pass's.
TEST(SnapshotAnim, ARestLetsGoForALaterPass)
{
	EXPECT_FALSE(ComputeTerminalReentry(107, 100, false)) << "the pass that led to the rest";
	EXPECT_TRUE(ComputeTerminalReentry(106, 106, false)) << "entered as the mirror came to rest";
	EXPECT_TRUE(ComputeTerminalReentry(107, 106, true)) << "a tic before the rest, a lap after the pass";
}

// [Kaori-Chani] A state naming no jump counts no tics left, so a record A_SetTics brought early
// is behind, where a state the mirror may leave by its own draw keeps its tics (c44d2).
TEST(SnapshotAnim, ABehindTestCountsNoTicsLeftInAStateNamingNoJump)
{
	const AnimReachOps ops = { 0 };
	EXPECT_EQ(0, ComputeMsBehindTicsLeft(false, 4));
	EXPECT_EQ(4, ComputeMsBehindTicsLeft(true, 4));
	EXPECT_TRUE(ComputeMsReaches(1, ComputeMsBehindTicsLeft(false, 4), 2, 3, ops))
		<< "its 4 class tics past the budget of 3, which A_SetTics may have cut";
	EXPECT_FALSE(ComputeMsReaches(1, ComputeMsBehindTicsLeft(true, 4), 2, 3, ops))
		<< "a state that may jump keeps them";
}

// [Kaori-Chani] A random duration crossed is flagged.
TEST(SnapshotAnim, AWalkFlagsRandomStates)
{
	int flags = 0;
	EXPECT_EQ(7, ComputeWalkChain(10, 1, 1, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(SNAP_WALK_RNG, flags);
}

// [Kaori-Chani] A Fast or Slow state the skill doesn't scale walks its own tics, unflagged.
TEST(SnapshotAnim, AFastOrSlowStateTheSkillLeavesWalksItsOwnTics)
{
	int flags = -1;
	EXPECT_EQ(8, ComputeWalkChain(11, 1, 2, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
	EXPECT_EQ(4, ComputeWalkChain(11, 1, 3, false, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
	EXPECT_EQ(9, ComputeWalkChain(12, 1, 2, true, false, flags, AnimWalkOps()));
	EXPECT_EQ(4, ComputeWalkChain(12, 1, 3, true, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
}

// [Kaori-Chani] A mirror walks up to 64 tics whole, its effects made, in whichever fill comes to
// it, and more than that whole with none, so neither leaves it behind.
TEST(SnapshotAnim, ACatchUpIsWholeWithItsEffectsToSixtyFourTicsAndWithNonePastThem)
{
	for (int since : { 1, 8, 9, 17, SNAP_STALL_MOST })
	{
		EXPECT_EQ(since, ComputeAnimCatchUp(since));
		EXPECT_EQ(0, ComputePastTics(since));
	}
	for (int since : { SNAP_STALL_MOST + 1, 280, 0x7FFF })
	{
		EXPECT_EQ(0, ComputeAnimCatchUp(since));
		EXPECT_EQ(since, ComputePastTics(since));
	}
	for (int since : { -10, 0, 0x8000, 0xFFF0 })
	{
		EXPECT_EQ(0, ComputeAnimCatchUp(since)) << "set past the clock, or another stream's";
		EXPECT_EQ(0, ComputePastTics(since));
	}
}

// [Kaori-Chani] At 2 fps a frame spans 17 tics, which the clock and a mirror keep up with.
TEST(SnapshotAnim, AMirrorKeepingUpAtTwoFramesASecondOwesEveryTic)
{
	int newest = 100, clock = 99, last = 99, owed = 0;
	for (int frame = 1; frame <= 70; ++frame)
	{
		newest += 17;
		clock = ComputeMirrorClock(clock, 17, newest);
		owed += ComputeAnimCatchUp(clock - last);
		last = clock;
	}
	EXPECT_EQ(99 + (70 * 17), clock) << "the clock keeps up";
	EXPECT_EQ(70 * 17, owed) << "every tic owed";
}

// [Kaori-Chani] An off-phase FAR mirror is skipped under 2 tics or under 2 frames since its last
// advance, and refreshed at 2 of each; one on its phase is never skipped.
TEST(SnapshotAnim, AnOffPhaseFarMirrorIsSkippedUnderTwoTicsOrTwoFrames)
{
	EXPECT_TRUE(ComputeFarSkips(true, 1, 1));
	EXPECT_TRUE(ComputeFarSkips(true, 1, 5)) << "a high rate's off tic";
	EXPECT_TRUE(ComputeFarSkips(true, 2, 1)) << "a two-tic lock's frame after an advance";
	EXPECT_FALSE(ComputeFarSkips(true, 2, 2)) << "two tics and two frames since";
	EXPECT_FALSE(ComputeFarSkips(true, 6, 3));
	EXPECT_FALSE(ComputeFarSkips(false, 0, 0)) << "on its phase";
	EXPECT_FALSE(ComputeFarSkips(false, 1, 1));
}

// [Kaori-Chani] A standing FAR mirror off its phase, far from the camera and the body and unsolid,
// is skipped before its sample, a class change waiting its phase, and each other input stops it.
TEST(SnapshotAnim, AFarMirrorIsSkippedBeforeItsSampleOnlyWhereItsPassesWouldLeaveIt)
{
	const SnapFarEarly base = { true, false, true, false, false,
		9000LL * 9000, 5744LL * 5744, -1, 640LL * 640, true, 1, 1 };
	EXPECT_TRUE(ComputeFarSkipsEarly(base));
	SnapFarEarly f = base;
	f.bStanding = false;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "no mirror yet, which the sample makes";
	f = base;
	f.bPlayer = true;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "a player's, whose exclusion drops it";
	f = base;
	f.bFar = false;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "not FAR";
	f = base;
	f.bProbe = true;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "the missile probe, which reads every record";
	f = base;
	f.camDistSq = f.farIn - 1;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "inside the far band's edge, so no longer FAR";
	f.camDistSq = f.farIn;
	EXPECT_TRUE(ComputeFarSkipsEarly(f)) << "at the edge, still FAR";
	f = base;
	f.bSolid = true;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "solid, which the solidity pass would clear";
	f = base;
	f.selfDistSq = f.collideOut;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "within the body's band";
	f.selfDistSq = f.collideOut + 1;
	EXPECT_TRUE(ComputeFarSkipsEarly(f)) << "past it";
	f = base;
	f.bOffPhase = false;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "on its phase";
	f = base;
	f.sinceTics = f.framesSince = 2;
	EXPECT_FALSE(ComputeFarSkipsEarly(f)) << "owed its refresh";
}

// [Kaori-Chani] A pass has nothing new only after a full run, at that run's gametic and stamp.
TEST(SnapshotAnim, APassHasNothingNewOnlyAtItsLastRunsGameticAndStamp)
{
	EXPECT_TRUE(ComputeGhostNothingNew(true, 70, 70, 5, 5));
	EXPECT_FALSE(ComputeGhostNothingNew(false, 70, 70, 5, 5)) << "no run yet";
	EXPECT_FALSE(ComputeGhostNothingNew(true, 70, 71, 5, 5)) << "a new tic";
	EXPECT_FALSE(ComputeGhostNothingNew(true, 70, 70, 5, 6)) << "new input";
	EXPECT_TRUE(ComputeGhostNothingNew(true, 70, 70, 0xFFFFFFFFu, 0xFFFFFFFFu))
		<< "a stamp at its wrap";
}

// [Kaori-Chani] Partial only at its last run's gametic, and any reason against it runs it in full.
TEST(SnapshotAnim, APassIsPartialOnlyAtItsLastRunsGameticWithNothingAgainstIt)
{
	EXPECT_TRUE(ComputeGhostPartial(true, false, false, false, false));
	EXPECT_FALSE(ComputeGhostPartial(false, false, false, false, false)) << "a new tic";
	EXPECT_FALSE(ComputeGhostPartial(true, true, false, false, false)) << "a reset";
	EXPECT_FALSE(ComputeGhostPartial(true, false, true, false, false)) << "fua_csnap_fullpass";
	EXPECT_FALSE(ComputeGhostPartial(true, false, false, true, false)) << "a recording";
	EXPECT_FALSE(ComputeGhostPartial(true, false, false, false, true)) << "the camera";
}

// [Kaori-Chani] Within a tic only something new for the mirror advances its animation.
TEST(SnapshotAnim, AnAnimationAdvancesWithinATicOnlyForSomethingNewOrUnderTheSetting)
{
	EXPECT_TRUE(ComputeAnimDue(false, false, false, false, false)) << "a new tic";
	EXPECT_FALSE(ComputeAnimDue(true, false, false, false, false)) << "nothing new within the tic";
	EXPECT_TRUE(ComputeAnimDue(true, true, false, false, false)) << "a record";
	EXPECT_TRUE(ComputeAnimDue(true, false, true, false, false)) << "held tics";
	EXPECT_TRUE(ComputeAnimDue(true, false, false, true, false)) << "a new mirror";
	EXPECT_TRUE(ComputeAnimDue(true, false, false, false, true)) << "fua_csnap_packetanim";
}

// [Kaori-Chani] The passcheck's first mirror names each part, each reason, its tier and its record.
TEST(SnapshotAnim, APassChecksFirstMirrorNamesItsPartsVisitTierAndRecord)
{
	char text[160];
	ComputePassCheckText(SNAP_CHECK_STATE | SNAP_CHECK_FRAME, -1, 2, true, text, sizeof(text));
	EXPECT_STREQ("state frame differing; not visited; far, a record set in the full round", text);
	ComputePassCheckText(SNAP_CHECK_POSE | SNAP_CHECK_ANCHOR | SNAP_CHECK_SPRITE | SNAP_CHECK_ALPHA,
		SNAP_VISIT_TOUCHED | SNAP_VISIT_DRIFTING | SNAP_VISIT_REMADE | SNAP_VISIT_HELD, 0, false,
		text, sizeof(text));
	EXPECT_STREQ("pose anchor sprite alpha differing; visited touched drifting remade held; near,"
		" no record set", text);
	ComputePassCheckText(SNAP_CHECK_LOOKS | SNAP_CHECK_ONEROUND, -1, -1, false, text,
		sizeof(text));
	EXPECT_STREQ("in one round only; not visited; no tier, no record set", text);
	ComputePassCheckText(SNAP_CHECK_ALPHA, SNAP_VISIT_DRIFTING, 3, false, text, sizeof(text));
	EXPECT_STREQ("alpha differing; visited drifting; no tier, no record set", text);
	ComputePassCheckText(SNAP_CHECK_STATE, SNAP_VISIT_REMADE, 1, false, text, sizeof(text));
	EXPECT_STREQ("state differing; visited remade; mid, no record set", text);
	ComputePassCheckText(SNAP_CHECK_ONEROUND, -1, 0, false, text, 8);
	EXPECT_STREQ("in one ", text) << "a text cut at its size";
}

// [Kaori-Chani] A resting mirror is one with nothing new, still, and no frame change due.
TEST(SnapshotAnim, ATicFillsVisitIsIdleOnlyForAStillMirrorWithNothingNewOrDue)
{
	EXPECT_TRUE(ComputeTicIdle(false, false, true, false, true, 5, 1));
	EXPECT_TRUE(ComputeTicIdle(false, false, true, false, true, -1, 1)) << "a state that lasts";
	EXPECT_TRUE(ComputeTicIdle(false, false, true, false, false, 0, 1)) << "no local animation";
	EXPECT_FALSE(ComputeTicIdle(true, false, true, false, true, 5, 1)) << "a record";
	EXPECT_FALSE(ComputeTicIdle(false, true, true, false, true, 5, 1)) << "drifting";
	EXPECT_FALSE(ComputeTicIdle(false, false, false, false, true, 5, 1)) << "moved";
	EXPECT_FALSE(ComputeTicIdle(false, false, true, true, true, 5, 1)) << "a new mirror";
	EXPECT_FALSE(ComputeTicIdle(false, false, true, false, true, 1, 1)) << "a frame change due";
}

// [Kaori-Chani] Held tics paid a frame early are a state alone, paid and still held making them up,
// any still held no further than the clock stands past the confirmed tic, with no record set.
TEST(SnapshotAnim, ACheckCountsHeldTicsPaidAFrameEarlyWhenPaidAndStillHeldMakeThemUp)
{
	EXPECT_TRUE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 2, 0, 2, 0, false));
	EXPECT_TRUE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 2, 0, 2, -1, true))
		<< "every tic paid, with a record and the clock behind";
	EXPECT_FALSE(ComputeCheckHeldPaid(SNAP_CHECK_STATE | SNAP_CHECK_FRAME, 2, 0, 2, 0, false))
		<< "the frame differs too";
	EXPECT_FALSE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 0, 0, 0, 4, false)) << "nothing held";
	EXPECT_FALSE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 2, 0, 3, 4, false)) << "a tic more paid";
	EXPECT_FALSE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 3, 1, 1, 4, false)) << "paid short";
	EXPECT_TRUE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 5, 2, 3, 2, false))
		<< "held again as far as the clock stands past";
	EXPECT_TRUE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 5, 1, 4, 3, false))
		<< "held again at a later action state, short of the clock";
	EXPECT_FALSE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 2, 1, 1, 0, false))
		<< "held again with the clock at the confirmed tic";
	EXPECT_FALSE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 5, 3, 2, 2, false))
		<< "held again past the clock";
	EXPECT_FALSE(ComputeCheckHeldPaid(SNAP_CHECK_STATE, 5, 2, 3, 2, true)) << "a record set";
}

// [Kaori-Chani] After a link silent for 61 tics the clock is at the newest tic in one frame and a
// mirror walks there whole, so a record that comes next finds neither short of it.
TEST(SnapshotAnim, ASilentLinksBacklogIsWalkedInOneFrame)
{
	int newest = 164, clock = 103, walk = 103;
	for (int frame = 1; frame <= 12; ++frame, ++newest)
	{
		clock = ComputeMirrorClock(clock, 1, newest);
		walk += ComputeAnimCatchUp(ComputeWalkSince(clock, (unsigned short)walk));
		EXPECT_EQ(clock, walk) << frame;
		EXPECT_GE(walk, newest - 1) << frame;
		EXPECT_LE(walk, newest - 1 + SNAP_MS_SLACK) << frame;
	}
}

// [Kaori-Chani] A walk behind the clock counts the tics since across the low word's wrap. One a
// record set past it is negative, up to what the clock catches up, and any further is not its own.
TEST(SnapshotAnim, AWalksTicsSinceAreNegativeForOneSetPastTheClock)
{
	EXPECT_EQ(0, ComputeWalkSince(1000, 1000));
	EXPECT_EQ(8, ComputeWalkSince(1000, 992));
	EXPECT_EQ(7, ComputeWalkSince(0x10005, 0xFFFE)) << "across the wrap";
	EXPECT_EQ(-10, ComputeWalkSince(1000, 1010));
	EXPECT_EQ(-7, ComputeWalkSince(0xFFFE, 0x0005)) << "past it across the wrap";
	EXPECT_EQ(-64, ComputeWalkSince(1000, 1064));
	EXPECT_EQ(0x10000 - 65, ComputeWalkSince(1000, 1065)) << "not its own clock";
	EXPECT_EQ(40000, ComputeWalkSince(40000, 0)) << "one not run for long";
}

// [Kaori-Chani] A record set leaves a mirror owing the clock's tics past its walk, at most as owed.
TEST(SnapshotAnim, ARecordSetLeavesAMirrorOwingOnlyTheClocksTicsPastItsWalk)
{
	EXPECT_EQ(0, ComputeSetOwed(3, 100, 100)) << "set to the clock: the held tics paid by it";
	EXPECT_EQ(-2, ComputeSetOwed(3, 100, 102)) << "set 2 past the clock";
	EXPECT_EQ(2, ComputeSetOwed(3, 102, 100)) << "the clock 2 past the set";
	EXPECT_EQ(3, ComputeSetOwed(3, 106, 100)) << "no more than it owed";
	EXPECT_EQ(0, ComputeSetOwed(0, 104, 100)) << "owing nothing, a set adds nothing";
	EXPECT_EQ(0, ComputeSetOwed(-3, 104, 100)) << "nor for one that was past it";
}

// [Kaori-Chani] At four frames a tic an odd FAR mirror is advanced on its own tics' frames alone,
// half of them, as before c26b, and owes every tic.
TEST(SnapshotAnim, AtHighRatesAFarMirrorSkipsItsWholeOffTic)
{
	const int id = 1;
	int gametic = 0, lastFrame = 0, lastTic = 0, owed = 0, refreshed = 0;
	for (int frame = 1; frame <= 400; ++frame)
	{
		if ((frame % 4) == 1)
			++gametic;
		if (ComputeFarSkips((id & 1) != (gametic & 1), gametic - lastTic, frame - lastFrame))
			continue;
		++refreshed;
		owed += ComputeAnimCatchUp(gametic - lastTic);
		lastFrame = frame;
		lastTic = gametic;
	}
	EXPECT_EQ(200, refreshed) << "the on tics' frames";
	EXPECT_EQ(99, lastTic);
	EXPECT_EQ(99, owed) << "every tic owed";
}

// [Kaori-Chani] At two tics a frame the tic's parity holds, so an odd FAR mirror on even tics is
// advanced on alternate frames, two frames apart at most, and owes every tic.
TEST(SnapshotAnim, AFarMirrorOffItsPhaseIsAdvancedTheFrameAfterASkip)
{
	const int id = 1;
	int gametic = 0, lastFrame = 0, lastTic = 0, owed = 0, most = 0;
	for (int frame = 1; frame <= 40; ++frame)
	{
		gametic += 2;
		const int since = frame - lastFrame;
		if (ComputeFarSkips((id & 1) != (gametic & 1), gametic - lastTic, since))
			continue;
		most = (since > most) ? since : most;
		owed += ComputeAnimCatchUp(gametic - lastTic);
		lastFrame = frame;
		lastTic = gametic;
	}
	EXPECT_EQ(2, most);
	EXPECT_EQ(80, lastTic) << "advanced to the last frame";
	EXPECT_EQ(80, owed) << "every tic owed";
}

// [Kaori-Chani] A FAR mirror off its phase as the clock makes up a 33-tic gap is advanced on that
// tic, as it would stand that far behind till the next frame.
TEST(SnapshotAnim, AFarMirrorIsNotSkippedOnTheTicAGapIsMadeUp)
{
	EXPECT_FALSE(ComputeFarSkips(true, 32, 1));
	EXPECT_FALSE(ComputeFarSkips(true, 9, 1));
	EXPECT_TRUE(ComputeFarSkips(true, 8, 1));
	EXPECT_TRUE(ComputeFarSkips(true, -3, 5)) << "one set past the clock waits";
}

// [Kaori-Chani] A threaded client's 31-tic stall, whose records it reads at once and whose tics it
// runs 4 and then 27 of, walks its mirrors to all it read in the first fill, as an inline one does.
TEST(SnapshotAnim, AStallsTicsSpreadOverFillsAreWalkedInTheFirst)
{
	int clock = ComputeMirrorClock(2022, 4, 2054);
	EXPECT_EQ(2053, clock);
	EXPECT_EQ(31, ComputeAnimCatchUp(clock - 2022));
	clock = ComputeMirrorClock(clock, 27, 2064);
	EXPECT_EQ(2067, clock) << "the rest of its tics go no further than ever";
}

// [Kaori-Chani] The mirror clock runs on the client's tics within the newest server tic told, so
// against a server at three tics in four it keeps the server's rate, not the client's.
TEST(SnapshotAnim, TheMirrorClockKeepsTheServersRate)
{
	EXPECT_EQ(101, ComputeMirrorClock(100, 1, 102)) << "in step with the server";
	EXPECT_EQ(105, ComputeMirrorClock(104, 3, 102)) << "held 4 past the newest less one";
	EXPECT_EQ(104, ComputeMirrorClock(104, 0, 100)) << "never set back";
	EXPECT_EQ(100, ComputeMirrorClock(100, -5, 100)) << "no tics back";
	EXPECT_EQ(119, ComputeMirrorClock(100, 1, 120)) << "behind: caught up at once";
	EXPECT_EQ(135, ComputeMirrorClock(100, 1, 136));
	EXPECT_EQ(159, ComputeMirrorClock(100, 34, 160)) << "past a second too";
	EXPECT_EQ(105, ComputeMirrorClock(100, 2, 106)) << "up to the newest less one";
	EXPECT_EQ(4999, ComputeMirrorClock(0, 400, 5000)) << "however far";
	int clock = 99, newest = 100;
	for (int t = 1; t <= 400; ++t)
	{
		if ((t % 4) != 0)
			++newest;
		clock = ComputeMirrorClock(clock, 1, newest);
	}
	EXPECT_EQ(400, newest);
	EXPECT_EQ(newest + 3, clock) << "300 server tics in 400 of the client's";
}

// [Kaori-Chani] A new mirror in the wire's state takes its remaining tics less their age, so a
// first state the server cut short ends on the server's tic.
TEST(SnapshotAnim, ANewMirrorTakesTheWiresRemainingTics)
{
	EXPECT_EQ(1, ComputeNewMirrorTics(2, 1, 0)) << "a +RANDOMIZE first state, cut";
	EXPECT_EQ(3, ComputeNewMirrorTics(8, 5, 2)) << "less its age";
	EXPECT_EQ(1, ComputeNewMirrorTics(8, 2, 5)) << "an age past it leaves one tic";
	EXPECT_EQ(8, ComputeNewMirrorTics(8, 255, 0)) << "unknown on the wire";
	EXPECT_EQ(-1, ComputeNewMirrorTics(-1, 4, 0)) << "a state that never ends";
}

// [Kaori-Chani] An actor's own ALWAYSFAST scales its Fast states whatever the skill, and its own
// NEVERFAST leaves them unless ALWAYSFAST is set too, as AActor::isFast reads them.
TEST(SnapshotAnim, AnActorsOwnFastFlagsComeBeforeTheSkill)
{
	EXPECT_TRUE(ComputeWalkFast(true, false, false));
	EXPECT_TRUE(ComputeWalkFast(true, true, false));
	EXPECT_FALSE(ComputeWalkFast(false, true, true));
	EXPECT_TRUE(ComputeWalkFast(false, false, true));
	EXPECT_FALSE(ComputeWalkFast(false, false, false));
}

// [Kaori-Chani] Where the skill scales them, a Fast state walks half its tics, a Slow one double.
TEST(SnapshotAnim, AScaledStateWalksItsScaledTics)
{
	int flags = -1;
	EXPECT_EQ(4, ComputeWalkChain(11, 1, 2, true, false, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
	EXPECT_EQ(9, ComputeWalkChain(12, 1, 4, false, true, flags, AnimWalkOps()));
	EXPECT_EQ(4, ComputeWalkChain(12, 1, 5, false, true, flags, AnimWalkOps()));
	EXPECT_EQ(0, flags);
}

// [Kaori-Chani] A mirror's own walk leaves a state at its tics left there, or past the states
// between, within the budget and the steps, crossing no endless or random state.
TEST(SnapshotAnim, AMirrorLeavesAStateWhereItsOwnWalkDoes)
{
	EXPECT_EQ(103, ComputeMirrorLeaves(1, 3, 1, 100, 8, false, false, AnimWalkOps())) << "in it";
	EXPECT_EQ(109, ComputeMirrorLeaves(1, 1, 3, 100, 8, false, false, AnimWalkOps()))
		<< "past the state between";
	EXPECT_EQ(112, ComputeMirrorLeaves(2, 3, 1, 100, 8, false, false, AnimWalkOps()))
		<< "round the loop, at the budget";
	EXPECT_EQ(-1, ComputeMirrorLeaves(2, 3, 1, 100, 7, false, false, AnimWalkOps()))
		<< "past it, as a mirror ahead is not a loop behind";
	EXPECT_EQ(-1, ComputeMirrorLeaves(5, -1, 1, 100, 8, false, false, AnimWalkOps()))
		<< "in an endless state";
	EXPECT_EQ(-1, ComputeMirrorLeaves(4, 2, 1, 100, 8, false, false, AnimWalkOps()))
		<< "the chain ends";
	EXPECT_EQ(-1, ComputeMirrorLeaves(10, 1, 4, 100, 8, false, false, AnimWalkOps()))
		<< "past a random state";
	EXPECT_EQ(-1, ComputeMirrorLeaves(6, 0, 1, 100, 8, false, false, AnimWalkOps()))
		<< "a zero-tic loop, to the steps";
	EXPECT_EQ(104, ComputeMirrorLeaves(11, 1, 4, 100, 8, true, false, AnimWalkOps()))
		<< "a Fast state between, halved";
	EXPECT_EQ(107, ComputeMirrorLeaves(12, 1, 4, 100, 8, false, true, AnimWalkOps()))
		<< "a Slow one, doubled";
}

// [Kaori-Chani] A record's state ends at its entry plus the tics it told, a 255's at its longest
// stay where one is given, and never where it never ends.
TEST(SnapshotAnim, ARecordsStateEndsByTheTicsItTold)
{
	EXPECT_EQ(105, ComputeRecordLeaves(100, 5, 10));
	EXPECT_EQ(450, ComputeRecordLeaves(100, 255, 350)) << "a long state, by its own";
	EXPECT_EQ(-1, ComputeRecordLeaves(100, 255, -1)) << "endless, or nothing given";
}

// [Kaori-Chani] A frame-agreeing record sets its mirror only where the two leave its state over a
// tic apart, both known, as netmirroronce's A_SetTics states were 8 and 9 apart.
TEST(SnapshotAnim, AnAgreeingRecordSetsAMirrorOffItsPhase)
{
	EXPECT_TRUE(ComputeAgreedRecordSets(844, 836)) << "a class's 10 tics against a told 2";
	EXPECT_TRUE(ComputeAgreedRecordSets(835, 844)) << "a class's 1 against a told 10";
	EXPECT_FALSE(ComputeAgreedRecordSets(110, 111)) << "a tic of jitter";
	EXPECT_FALSE(ComputeAgreedRecordSets(111, 110));
	EXPECT_FALSE(ComputeAgreedRecordSets(110, 110));
	EXPECT_FALSE(ComputeAgreedRecordSets(-1, 110)) << "the mirror's walk can't say";
	EXPECT_FALSE(ComputeAgreedRecordSets(110, -1)) << "nor the record";
}

// [Kaori-Chani] A stale wire's state has ended once the mirror's clock reaches its end, and one
// that never ends never has.
TEST(SnapshotAnim, AStaleWiresStateEndsByTheMirrorsClock)
{
	EXPECT_TRUE(ComputeWireEnded(834, 835, INT_MIN)) << "netmirroronce's lead-in, a tic past";
	EXPECT_TRUE(ComputeWireEnded(835, 835, INT_MIN));
	EXPECT_FALSE(ComputeWireEnded(836, 835, INT_MIN)) << "no telling when the mirror left it";
	EXPECT_FALSE(ComputeWireEnded(-1, 835, 835));
}

// [Kaori-Chani] A mirror a tic ahead enters its effect's state 2 on the tic a hard resync comes, a
// tic before the record's state 1 ends, and isn't set back to 1 to make the effect again.
TEST(SnapshotAnim, AMirrorATicAheadOfAStaleWireIsntSetBack)
{
	const AnimBranchOps none = { -1, 0, -1, 0 };
	const int clock = 835;
	EXPECT_TRUE(ComputeMsWalkedOn(1, 2, clock + 1, clock, clock, none));
	EXPECT_TRUE(ComputeMsWalkedOn(1, 2, clock + SNAP_MS_SLACK, clock, clock, none));
	EXPECT_FALSE(ComputeMsWalkedOn(1, 2, clock + SNAP_MS_SLACK + 1, clock, clock, none));
}

// [Kaori-Chani] One that is wrong still is: on a state the record's doesn't lead to, or not yet,
// or in the state after the record's since a lap of the loop before.
TEST(SnapshotAnim, AMirrorThatIsWrongIsSetToAStaleWire)
{
	const AnimBranchOps none = { -1, 0, -1, 0 };
	const int clock = 835;
	EXPECT_FALSE(ComputeMsWalkedOn(4, 2, clock + 1, clock, clock, none)) << "off its chain";
	EXPECT_FALSE(ComputeMsWalkedOn(2, 1, clock + 1, clock, clock, none)) << "5 tics on";
	EXPECT_FALSE(ComputeMsWalkedOn(1, 2, clock + 1, clock, clock - 30, none)) << "the last lap's";
	EXPECT_FALSE(ComputeMsWalkedOn(1, 2, clock + 30, clock, clock, none)) << "30 tics early";
}

// [Kaori-Chani] A record walks a mirror its clamp left short to the tic before its entry, as the
// tracer's walk before its death, up to SNAP_MS_CATCHUP tics (c44d6).
TEST(SnapshotAnim, ARecordWalksAMirrorToTheTicBeforeItsEntry)
{
	EXPECT_EQ(8, ComputeMsCatchUpTics(580, 589)) << "smokeR's clamped tracer";
	EXPECT_EQ(0, ComputeMsCatchUpTics(588, 589)) << "at the tic before";
	EXPECT_EQ(0, ComputeMsCatchUpTics(590, 589)) << "past it";
	EXPECT_EQ(SNAP_MS_CATCHUP, ComputeMsCatchUpTics(588 - SNAP_MS_CATCHUP, 589));
	EXPECT_EQ(0, ComputeMsCatchUpTics(587 - SNAP_MS_CATCHUP, 589)) << "past the walk's reach";
}

// [Kaori-Chani] A step held on the tic before a record's entry runs at that tic where its chain
// or a synced draw lands on the record's state, whatever its frame's tics left (c44d7).
TEST(SnapshotAnim, AHeldDrawRunsAtTheRecordsEntryTic)
{
	EXPECT_TRUE(ComputeMsDrawsHeld(832, 833, true));
	EXPECT_FALSE(ComputeMsDrawsHeld(831, 833, true)) << "short of the tic before";
	EXPECT_FALSE(ComputeMsDrawsHeld(833, 833, true)) << "at the entry";
	EXPECT_FALSE(ComputeMsDrawsHeld(832, 833, false)) << "nothing landing there";
}

// [Kaori-Chani] A new mirror's first record runs a state the server entered lately by a walk, as a
// tracer's second frame, and not where its spawn lands or on a gap's re-seed (c44d6).
TEST(SnapshotAnim, ANewMirrorsFirstRecordRunsAStateEnteredLately)
{
	EXPECT_TRUE(ComputeMsSeedRuns(true, true, 0, false));
	EXPECT_TRUE(ComputeMsSeedRuns(true, true, SNAP_MS_SLACK, false));
	EXPECT_FALSE(ComputeMsSeedRuns(true, true, SNAP_MS_SLACK + 1, false)) << "entered long ago";
	EXPECT_FALSE(ComputeMsSeedRuns(true, true, -1, false)) << "no age";
	EXPECT_FALSE(ComputeMsSeedRuns(true, true, 0, true)) << "entered on its actor's first tic";
	EXPECT_FALSE(ComputeMsSeedRuns(false, true, 0, false)) << "a gap's re-seed";
	EXPECT_FALSE(ComputeMsSeedRuns(true, false, 0, false)) << "seeded on an earlier tic";
}

// [MGOOOOOO] A new mirror runs its actor's first tic on the tic the server ran it, once.
TEST(SnapshotAnim, ANewMirrorRunsItsActorsFirstTicOnce)
{
	SnapLeadInFacts f = { false, false, true, true, false, false, true, 101, 1, 100 };
	SnapLeadIn lead = ComputeLeadIn(f, 8);
	EXPECT_TRUE(lead.bRuns);
	EXPECT_EQ(100, lead.tic);
	EXPECT_EQ(0u, lead.owed);
	EXPECT_EQ(100, lead.lastEntry);

	f.newestTic = 104;
	f.spawnAge = 4;
	lead = ComputeLeadIn(f, 8);
	EXPECT_TRUE(lead.bRuns) << "told three tics late";
	EXPECT_EQ(100, lead.tic);
	EXPECT_EQ(3u, lead.owed);

	f.entryTic = 101;
	lead = ComputeLeadIn(f, 8);
	EXPECT_EQ(101, lead.tic) << "spawned after its list ran, it ticks first a tic later";
	EXPECT_EQ(2u, lead.owed);
	EXPECT_EQ(101, lead.lastEntry);

	f.bLaps = true;
	lead = ComputeLeadIn(f, 8);
	EXPECT_EQ(100, lead.tic) << "in a loop of a tic that is its second lap";
	EXPECT_EQ(100, lead.lastEntry);
	f.bLaps = false;
	f.bSpawn = true;
	lead = ComputeLeadIn(f, 8);
	EXPECT_EQ(100, lead.tic) << "in its spawn state, which none enters on its first tic, it is a lap of two";
	EXPECT_EQ(100, lead.lastEntry);
	f.bSpawn = false;

	f.bNamed = false;
	lead = ComputeLeadIn(f, 8);
	EXPECT_EQ(100, lead.tic) << "a state its run went on to says nothing of that tic";
	EXPECT_EQ(100, lead.lastEntry);

	f.bSeen = true;
	lead = ComputeLeadIn(f, 8);
	EXPECT_FALSE(lead.bRuns) << "an earlier mirror of it ran it";
	EXPECT_EQ(100, lead.lastEntry) << "and its entries are still that tic's";
	f.bSeen = false;
	f.bCopyTicked = true;
	EXPECT_FALSE(ComputeLeadIn(f, 8).bRuns) << "its legacy copy ran it";
}

// [MGOOOOOO] An actor older than the window runs it here and now where it stands still, as a joiner's lamp, and never a shot in flight.
TEST(SnapshotAnim, AnOldActorsFirstTicIsRunNowUnlessItMoves)
{
	SnapLeadInFacts f = { false, false, true, true, false, false, false, 5000, 0, 200 };
	SnapLeadIn lead = ComputeLeadIn(f, 8);
	EXPECT_TRUE(lead.bRuns);
	EXPECT_EQ(4999, lead.tic);
	EXPECT_EQ(0u, lead.owed);
	EXPECT_EQ(4999, lead.lastEntry);

	f.bNamed = false;
	lead = ComputeLeadIn(f, 8);
	EXPECT_TRUE(lead.bRuns);
	EXPECT_EQ(SNAP_MS_NORUN, lead.lastEntry) << "a later state's entry is its own";

	f.bMoves = true;
	EXPECT_FALSE(ComputeLeadIn(f, 8).bRuns);
	f.spawnAge = 9;
	EXPECT_FALSE(ComputeLeadIn(f, 8).bRuns) << "a tic past the window";
	f.spawnAge = 8;
	EXPECT_TRUE(ComputeLeadIn(f, 8).bRuns);

	f.bLands = false;
	lead = ComputeLeadIn(f, 8);
	EXPECT_FALSE(lead.bRuns) << "a record of another run";
	EXPECT_EQ(SNAP_MS_NORUN, lead.lastEntry);
}

// [Kaori-Chani] A Death that began on 200 for a client whose first snapshot was of 100.
TEST(SnapshotAnim, WhatBeganHereCantHaveRunYet)
{
	EXPECT_TRUE(ComputeMsBeganHere(200, 100, false, false, -1));
	EXPECT_TRUE(ComputeMsBeganHere(100, 100, false, false, -1)) << "on the first";
	EXPECT_FALSE(ComputeMsBeganHere(99, 100, false, false, -1)) << "it joined later";
	EXPECT_FALSE(ComputeMsBeganHere(200, 100, true, false, -1)) << "a mirror made again";
	EXPECT_FALSE(ComputeMsBeganHere(200, 100, false, true, 200)) << "its detour ran it";
	EXPECT_FALSE(ComputeMsBeganHere(214, 100, false, true, 200)) << "and its next frame";
	EXPECT_TRUE(ComputeMsBeganHere(200, 100, false, true, 199 - SNAP_HEAD_HORIZON))
		<< "a detour long before, as a pain's";
}

// [Kaori-Chani] A seed naming a death chain the mirror isn't in, entered lately, is a hit (B.48).
TEST(SnapshotAnim, ASeedIntoItsDeathChainIsAHit)
{
	EXPECT_TRUE(ComputeMsSeedDies(true, false, 0, true, false));
	EXPECT_TRUE(ComputeMsSeedDies(true, false, SNAP_MS_SLACK, true, false));
	EXPECT_FALSE(ComputeMsSeedDies(true, false, SNAP_MS_SLACK + 1, true, false))
		<< "the impact long past";
	EXPECT_TRUE(ComputeMsSeedDies(true, false, SNAP_HEAD_HORIZON, false, false))
		<< "it stood alive here";
	EXPECT_FALSE(ComputeMsSeedDies(true, false, SNAP_HEAD_HORIZON + 1, false, false));
	EXPECT_TRUE(ComputeMsSeedDies(true, false, SNAP_HEAD_HORIZON, true, true)) << "a late enter";
	EXPECT_FALSE(ComputeMsSeedDies(true, false, SNAP_HEAD_HORIZON + 1, true, true));
	EXPECT_FALSE(ComputeMsSeedDies(true, false, -1, false, false)) << "no age";
	EXPECT_FALSE(ComputeMsSeedDies(true, true, 0, false, false)) << "already dying";
	EXPECT_FALSE(ComputeMsSeedDies(false, false, 0, false, false)) << "no death chain";
}

// [Kaori-Chani] The early test holds only a step past the tic a record's entry confirms, so a
// first draw at the entry's tic runs, as netjumpdraw's at 877 (class A, c44d7).
TEST(SnapshotAnim, AHoldTakesOnlyStepsPastTheConfirmedTic)
{
	EXPECT_TRUE(ComputeMsStepHeld(true, 878, 877));
	EXPECT_FALSE(ComputeMsStepHeld(true, 877, 877)) << "the confirmed tic";
	EXPECT_FALSE(ComputeMsStepHeld(true, 870, 877)) << "before it";
	EXPECT_FALSE(ComputeMsStepHeld(false, 878, 877)) << "no hold";
}

// [Kaori-Chani] 4bc44d11's id 104, a death record entered at 550 whose head the jump sets at 542:
// its walk runs steps to 541, not to 549, and a record on no death chain walks to its entry's eve.
TEST(SnapshotAnim, ADeathRecordsWalkStopsBeforeItsHead)
{
	EXPECT_EQ(541, ComputeMsWalkConfirmed(550, 542, true));
	EXPECT_EQ(549, ComputeMsWalkConfirmed(550, 542, false));
}

// [Kaori-Chani] A chain's tics from its head to a state are each state's own, and none past the
// mirror's state, a random or endless stay, an end or the steps (class E, c44d7).
TEST(SnapshotAnim, AChainsTicsRunFromItsHeadToTheState)
{
	EXPECT_EQ(7, ComputeMsChainTics(1, 3, 0, AnimWalkOps()));
	EXPECT_EQ(0, ComputeMsChainTics(1, 1, 0, AnimWalkOps())) << "the head itself";
	EXPECT_EQ(1, ComputeMsChainTics(13, 5, 0, AnimWalkOps())) << "into a hold";
	EXPECT_EQ(-1, ComputeMsChainTics(1, 3, 2, AnimWalkOps())) << "past the mirror's state";
	EXPECT_EQ(-1, ComputeMsChainTics(1, 3, 3, AnimWalkOps())) << "in it already, a loop's lap";
	EXPECT_EQ(-1, ComputeMsChainTics(10, 4, 0, AnimWalkOps())) << "a random state";
	EXPECT_EQ(-1, ComputeMsChainTics(5, 1, 0, AnimWalkOps())) << "an endless stay";
	EXPECT_EQ(-1, ComputeMsChainTics(4, 1, 0, AnimWalkOps())) << "the chain ends";
	EXPECT_EQ(-1, ComputeMsChainTics(6, 1, 0, AnimWalkOps())) << "a zero-tic loop";
	EXPECT_EQ(-1, ComputeMsChainTics(0, 1, 0, AnimWalkOps())) << "no head";
}

// [Kaori-Chani] A chain's head was entered its tics before the record's entry (class E, c44d7).
TEST(SnapshotAnim, AChainsHeadDepartsItsTicsBeforeTheEntry)
{
	EXPECT_EQ(876, ComputeMsDepartureTic(883, 7));
	EXPECT_EQ(883, ComputeMsDepartureTic(883, 0)) << "the record's own state";
	EXPECT_EQ(883, ComputeMsDepartureTic(883, -1)) << "no chain";
}

// [Kaori-Chani] A new mirror replays the tics its actor lived past its frame's, up to
// SNAP_MS_CATCHUP, and only on a fresh ring (class F, c44d7).
TEST(SnapshotAnim, ANewMirrorReplaysFromItsActorsSpawn)
{
	EXPECT_EQ(3, ComputeMsSpawnReplay(true, 5, 2));
	EXPECT_EQ(0, ComputeMsSpawnReplay(true, 2, 2)) << "spawned in the frame";
	EXPECT_EQ(0, ComputeMsSpawnReplay(true, 0, 2)) << "on time";
	EXPECT_EQ(28, ComputeMsSpawnReplay(true, 30, 2, 35)) << "a missile run through lag";
	EXPECT_EQ(SNAP_MS_CATCHUP, ComputeMsSpawnReplay(true, 2 + SNAP_MS_CATCHUP, 2));
	EXPECT_EQ(0, ComputeMsSpawnReplay(true, 3 + SNAP_MS_CATCHUP, 2)) << "past the reach";
	EXPECT_EQ(0, ComputeMsSpawnReplay(false, 5, 2)) << "not fresh";
}

// [Kaori-Chani] A trail's mirror made 4 tics past its spawn state's record starts from there.
TEST(SnapshotAnim, AMirrorMadeLateStartsWithItsFirstRecord)
{
	EXPECT_EQ(4, ComputeMsFirstLate(true, 1203, 1199));
	EXPECT_EQ(1, ComputeMsFirstLate(true, 1200, 1199));
	EXPECT_EQ(0, ComputeMsFirstLate(true, 1199, 1199)) << "made as it was told";
	EXPECT_EQ(0, ComputeMsFirstLate(true, 1198, 1199)) << "a shorter stay of its own";
	EXPECT_EQ(0, ComputeMsFirstLate(false, 1203, 1199)) << "a ring that ran before";
	EXPECT_EQ(0, ComputeMsFirstLate(true, -1, 1199)) << "a state it never leaves";
	EXPECT_EQ(0, ComputeMsFirstLate(true, 1203, -1)) << "nor the server's actor";
	EXPECT_EQ(9, ComputeMsFirstLate(true, 1209, 1200, 9));
	EXPECT_EQ(0, ComputeMsFirstLate(true, 1210, 1200, 9)) << "too long ago";
}

// [Kaori-Chani] Only a moving missile's replay is placed, back along its velocity (c44d12).
TEST(SnapshotAnim, OnlyAMovingMissilesReplayIsPlaced)
{
	EXPECT_TRUE(ComputeMsReplayPlaced(true, true));
	EXPECT_FALSE(ComputeMsReplayPlaced(true, false)) << "stopped at its block, as ball D";
	EXPECT_FALSE(ComputeMsReplayPlaced(false, true)) << "a walker's steps aren't its velocity";
	EXPECT_FALSE(ComputeMsReplayPlaced(false, false));
}

// [MGOOOOOO] "----" keeps both parts whatever its frame letter, "####" the sprite, '#' the frame, and a plain state neither.
TEST(KeptLook, WhatEachKindOfStateKeeps)
{
	const LookKeeps both = ComputeLookKeeps(true, false, false), sprite = ComputeLookKeeps(false, true, false);
	const LookKeeps frame = ComputeLookKeeps(false, false, true), none = ComputeLookKeeps(false, false, false);
	EXPECT_TRUE(both.sprite && both.frame);
	EXPECT_TRUE(sprite.sprite && !sprite.frame);
	EXPECT_TRUE(!frame.sprite && frame.frame);
	EXPECT_TRUE(!none.sprite && !none.frame);
}

// [MGOOOOOO] Each kept part comes from the picture held and the other from the state.
TEST(KeptLook, TheKeptPartsComeFromTheHeldPicture)
{
	const StateLook own = { 1, 0 }, held = { 40, 7 };
	const auto shown = [&](bool sprite, bool frame) { return ComputeShownLook(own, LookKeeps{ sprite, frame }, held); };
	EXPECT_EQ(40, shown(true, true).sprite);
	EXPECT_EQ(7, shown(true, true).frame);
	EXPECT_EQ(40, shown(true, false).sprite);
	EXPECT_EQ(0, shown(true, false).frame);
	EXPECT_EQ(1, shown(false, true).sprite);
	EXPECT_EQ(7, shown(false, true).frame);
	EXPECT_EQ(1, shown(false, false).sprite);
	EXPECT_EQ(0, shown(false, false).frame);
}

// [MGOOOOOO] An afterimage's picture is what its state keeps, a pose of another frame isn't.
TEST(KeptLook, APoseOfAnotherFrameIsNoKeptLook)
{
	const StateLook own = { 1, 1 }, image = { 40, 1 }, pose = { 40, 7 };
	EXPECT_TRUE(ComputeLookKept(own, LookKeeps{ true, false }, image));
	EXPECT_FALSE(ComputeLookKept(own, LookKeeps{ true, false }, pose));
	EXPECT_TRUE(ComputeLookKept(own, LookKeeps{ true, true }, pose)) << "a state that keeps both";
	EXPECT_FALSE(ComputeLookKept(own, LookKeeps{ false, true }, image)) << "one with a sprite of its own";
	EXPECT_FALSE(ComputeLookKept(own, LookKeeps{ false, false }, own));
}

// [MGOOOOOO] A state of its own sprite in the frame it finds goes on in that, as one that stands as it last walked.
TEST(KeptLook, AFrameAloneIsKeptToo)
{
	const StateLook own = { 1, 0 }, walked = { 1, 3 }, other = { 40, 3 };
	EXPECT_TRUE(ComputeLookKept(own, LookKeeps{ false, true }, walked));
	EXPECT_FALSE(ComputeLookKept(own, LookKeeps{ false, true }, other)) << "a sprite not its own";
	EXPECT_FALSE(ComputeLookKept(own, LookKeeps{ false, false }, walked)) << "a state that keeps nothing";
}

// [MGOOOOOO] A disguise stays on through the states of its class's spawn sprite, as a skin does.
TEST(KeptLook, ACopiedSpriteOutlastsStatesOfTheSpawnSprite)
{
	const int spawn = 30, other = 31, empty = 0;
	EXPECT_TRUE(ComputeSkinKept(spawn, spawn, empty, false, false));
	EXPECT_FALSE(ComputeSkinKept(other, spawn, empty, false, false)) << "a state with another sprite shows it";
	EXPECT_FALSE(ComputeSkinKept(empty, empty, empty, false, false)) << "a class that begins unseen";
	EXPECT_FALSE(ComputeSkinKept(spawn, spawn, empty, true, false)) << "NOSKIN";
	EXPECT_FALSE(ComputeSkinKept(spawn, spawn, empty, false, true)) << "a player's body";
}

TEST(KeptRest, countsTheTicsAPictureNoNewMirrorHasIsShown)
{
	const StateLook spawn = { 5, 0 }, taken = { 7, 0 }, turned = { 5, 3 };
	EXPECT_EQ(1, ComputeKeptRest(0, taken, spawn));
	EXPECT_EQ(1, ComputeKeptRest(0, turned, spawn));
	EXPECT_EQ(SNAP_KEPT_REST, ComputeKeptRest(SNAP_KEPT_REST - 1, taken, spawn));
	EXPECT_EQ(SNAP_KEPT_REST, ComputeKeptRest(SNAP_KEPT_REST, taken, spawn));
	EXPECT_EQ(0, ComputeKeptRest(20, spawn, spawn)) << "what any mirror starts in";
}

// [MGOOOOOO] A run's first angle, worked back from its last and the turns between.
TEST(SnapshotAnim, ATurningRunBeginsWhereItsTurnsLeadToItsEnd)
{
	const uint32_t eighth = 0x20000000u, end = 0x40000000u;
	EXPECT_EQ(end, ComputeRunStart<uint32_t>(end, end + 8u * eighth)) << "a whole ring";
	EXPECT_EQ(end - eighth, ComputeRunStart<uint32_t>(end, end + eighth)) << "a spiral's step";
	EXPECT_EQ(0xE0000000u, ComputeRunStart<uint32_t>(0u, eighth)) << "past a whole turn";
	EXPECT_EQ(end, ComputeRunStart<uint32_t>(end, end)) << "a turn that sets, or none";
	EXPECT_EQ(-5, ComputeRunStart<int>(10, 25)) << "a pitch";
}

TEST(NetSnapshotAnimCompute, AToldRunIsNotTheWalksAndTheEndRunsItsOwn)
{
	SnapMsRing<int> ring = {};
	SnapMsReplay<int> replay = {};
	ComputeMsPush(ring, 7, 90, 380, true);
	ComputeMsPushTold(ring, 8, 100, 383);
	ComputeMsPushTold(ring, 8, 100, 383);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 8, 383, 0)) << "the walk comes to it";
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 7, 380, 0));
	ComputeMsForgetTold(ring);
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 8, 383, 0)) << "the end's own run";
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 7, 380, 0)) << "one the mirror ran stays";
	ComputeMsMarkTold(ring, 9);
	ComputeMsMarkTold(ring, 7);
	ComputeMsForgetTold(ring);
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 7, 380, 0)) << "till it was told too, so the end's is another";
}

TEST(NetSnapshotAnimCompute, AToldLapLeavesTheOnesBeforeItRun)
{
	SnapMsRing<int> ring = {};
	SnapMsReplay<int> replay = {};
	for (int tic = 380; tic < 383; ++tic)
		ComputeMsPush(ring, 7, tic - 290, tic, true);
	ComputeMsPushTold(ring, 7, 93, 383);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 7, 383, 0));
	ComputeMsForgetTold(ring);
	EXPECT_FALSE(ComputeMsRunOnce(ring, replay, 7, 382, 0)) << "a lap of its own";
	EXPECT_TRUE(ComputeMsRunOnce(ring, replay, 7, 383, 0)) << "the end's";
}

TEST(NetSnapshotAnimCompute, AWalkMakesTheLapsBeforeAToldOneStill)
{
	SnapMsReplay<int> replay = {};
	SnapMsRing<int> loop = {};
	ComputeMsPush(loop, 7, 90, 380, true);
	ComputeMsPushTold(loop, 7, 93, 383);
	EXPECT_FALSE(ComputeMsRunOnce(loop, replay, 7, 380, 0)) << "one it made";
	ComputeMsPush(loop, 7, 90, 380, true);
	for (int tic = 381; tic < 383; ++tic)
	{
		EXPECT_TRUE(ComputeMsRunOnce(loop, replay, 7, tic, 0)) << tic;
		ComputeMsPush(loop, 7, tic - 290, tic, true);
		EXPECT_FALSE(ComputeMsRunOnce(loop, replay, 7, tic, 0)) << tic << " again";
	}
	EXPECT_FALSE(ComputeMsRunOnce(loop, replay, 7, 383, 0)) << "the told one";
	ComputeMsForgetTold(loop);
	EXPECT_FALSE(ComputeMsRunOnce(loop, replay, 7, 382, 0));
	EXPECT_TRUE(ComputeMsRunOnce(loop, replay, 7, 383, 0)) << "the end's";

	SnapMsRing<int> two = {};
	ComputeMsPush(two, 7, 90, 380, true);
	ComputeMsPush(two, 8, 90, 380, true);
	ComputeMsPushTold(two, 7, 92, 382);
	EXPECT_TRUE(ComputeMsRunOnce(two, replay, 7, 381, 0)) << "a loop of two frames";
	ComputeMsPush(two, 8, 91, 380, true);
	ComputeMsPush(two, 7, 91, 381, true);
	EXPECT_FALSE(ComputeMsRunOnce(two, replay, 7, 381, 0));
	EXPECT_FALSE(ComputeMsRunOnce(two, replay, 7, 382, 0)) << "the told one";
}

TEST(NetSnapshotAnimCompute, AWalkRunsNothingPastItsActorsToldEnd)
{
	EXPECT_FALSE(ComputeMsPastEnd(0, 383)) << "none told";
	EXPECT_FALSE(ComputeMsPastEnd(383, 382));
	EXPECT_FALSE(ComputeMsPastEnd(383, 383)) << "its last tic";
	EXPECT_TRUE(ComputeMsPastEnd(383, 384));
	EXPECT_TRUE(ComputeMsStepRan(false, 0, 384));
	EXPECT_TRUE(ComputeMsStepRan(false, 383, 383));
	EXPECT_FALSE(ComputeMsStepRan(false, 383, 384)) << "so the end can run that state on its own tic";
	EXPECT_FALSE(ComputeMsStepRan(true, 0, 380));
}

TEST(NetSnapshotAnimCompute, ARunBeginsWhereTheMirrorStandsUntilItsEndIsTold)
{
	const uint32_t eighth = 0x20000000u, now = 2u * eighth;
	EXPECT_EQ(now - eighth, ComputeRunFrom<uint32_t>(now, now + eighth, 384, 383)) << "the angle is the run's end";
	EXPECT_EQ(now, ComputeRunFrom<uint32_t>(now, now + eighth, 383, 383)) << "the angle is the tic's before the run";
	EXPECT_EQ(now, ComputeRunFrom<uint32_t>(now, now + eighth, 300, 383)) << "and an older one";
	EXPECT_EQ(10, ComputeRunFrom<int>(10, 25, 300, 383)) << "a pitch";
}

// [Kaori-Chani] A client that stood still for 42 tics runs 34 of them and then 8, and its mirrors
// walk all 42 in the first frame with their rings kept, as for any stall they make up whole.
TEST(SnapshotAnim, AStallPastASecondIsWalkedWholeWithItsRingsKept)
{
	const int newest = 143, behind = newest - 1 - 100;
	const int clock = ComputeMirrorClock(100, 34, newest);
	EXPECT_EQ(142, clock);
	EXPECT_FALSE(ComputeMsRingRestarts(false, true, 34, 34, behind));
	EXPECT_EQ(42, ComputeAnimCatchUp(clock - 100));
	EXPECT_EQ(146, ComputeMirrorClock(clock, 8, newest)) << "the client's last 8";
}

// [Kaori-Chani] A joining client's new mirror in a 200-tic spawn frame, told of a loop's state 38
// tics in that draws the same, is set there, as by its own walk it would loop 200 tics late.
TEST(SnapshotAnim, ANewMirrorThatCantReachItsFirstRecordsStateInTimeIsSetThere)
{
	EXPECT_TRUE(ComputeNewMirrorSets(true, true, false, -1));
	EXPECT_FALSE(ComputeNewMirrorSets(true, true, false, 260)) << "its walk says when";
	EXPECT_FALSE(ComputeNewMirrorSets(true, true, true, -1)) << "in the state told, its tics taken";
	EXPECT_FALSE(ComputeNewMirrorSets(true, false, false, -1)) << "a replay walked it on";
	EXPECT_FALSE(ComputeNewMirrorSets(false, true, false, -1)) << "one that walked before";
}

namespace {
// [Kaori-Chani] 1 to 4, each acting but 1, where 4 rests; 11 to 14 whose last loops on 13; and 21
// to 25, 22 of which may jump to 24 or back to 21, where 25 rests. 31 to 33 end in a jump to 32,
// and 1000 goes on through more states than are followed.
struct AnimLeftOps
{
	int Next(int s) const
	{
		if (s == 14)
			return 13;
		if (s >= 1000)
			return (s < 1000 + 2 * SNAP_MS_LEFT_REACH) ? s + 1 : 0;
		return ((s % 10 == 0) || (s == 4) || (s == 25) || (s == 33) || (s > 33)) ? 0 : s + 1;
	}
	int Targets(int s, int* pOut, int) const
	{
		if (s == 22)
		{
			pOut[0] = 24;
			pOut[1] = 21;
			return 2;
		}
		if (s == 33)
			pOut[0] = 32;
		return (s == 33) ? 1 : 0;
	}
	bool Acts(int s) const { return s % 10 != 1; }
};
static std::vector<int> animtest_Left(int from, int to)
{
	int out[SNAP_MS_WAY];
	const int n = ComputeMsLeftForGood(from, to, AnimLeftOps(), out);
	return std::vector<int>(out, out + n);
}
}

// [Kaori-Chani] A joining client's mirror set in a rest past a frame that sets a variable and the
// one whose script reads it runs both, in that order, and the rest's own, each once.
TEST(SnapshotAnim, TheFramesAnActorLeftForGoodAreRunInOrder)
{
	EXPECT_EQ(std::vector<int>({ 2, 3, 4 }), animtest_Left(1, 4));
	EXPECT_EQ(std::vector<int>({ 2 }), animtest_Left(1, 2)) << "none it hasn't come to";
	EXPECT_EQ(std::vector<int>({ 4 }), animtest_Left(4, 4));
}

// [Kaori-Chani] Those its loop comes round to again are left out, whether by its chain or a jump.
TEST(SnapshotAnim, TheFramesALoopComesBackToArentLeftForGood)
{
	EXPECT_EQ(std::vector<int>({ 12 }), animtest_Left(11, 13));
	EXPECT_EQ(std::vector<int>({ 12 }), animtest_Left(11, 14));
	EXPECT_EQ(std::vector<int>(), animtest_Left(13, 14));
	EXPECT_EQ(std::vector<int>(), animtest_Left(31, 33)) << "33 jumps back to 32";
}

// [Kaori-Chani] And those a jump may have skipped, as the server may never have run them, or any
// where the chain doesn't lead to the state told.
TEST(SnapshotAnim, AFrameAJumpMayHaveSkippedIsntRunLate)
{
	EXPECT_EQ(std::vector<int>({ 22, 24, 25 }), animtest_Left(21, 25)) << "23 is unsure";
	EXPECT_EQ(std::vector<int>({ 24 }), animtest_Left(24, 24));
	EXPECT_EQ(std::vector<int>(), animtest_Left(1, 13));
	EXPECT_EQ(std::vector<int>(), animtest_Left(4, 1));
	EXPECT_EQ(std::vector<int>(), animtest_Left(0, 0));
}

// [Kaori-Chani] Nor where none of them acts, or the state told leads on through too many to follow.
TEST(SnapshotAnim, NoFrameIsLeftForGoodWhereNoneActsOrTheWayOnIsTooLong)
{
	EXPECT_EQ(std::vector<int>(), animtest_Left(1, 1));
	EXPECT_EQ(std::vector<int>(), animtest_Left(1000, 1002));
}
