// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gameloop/computation/threadedtic_compute.h"

#include <gtest/gtest.h>

using zx::gameloop::ComputeHeldFrame;
using zx::gameloop::ComputeTakeBackDue;
using zx::gameloop::ComputeThreadedTic;
using zx::gameloop::ThreadedTicIn;

namespace {
const ThreadedTicIn kOn = { true, true, false, false, false, false, false, false, false, false };
}

TEST(ThreadedTic, ALevelTheBackendDrawsAloneRunsOnTheGameThread)
{
	EXPECT_TRUE(ComputeThreadedTic(kOn));
}

TEST(ThreadedTic, AnythingThatReadsTheLiveGameOrHoldsTicsBackRunsInline)
{
	ThreadedTicIn in = kOn; in.enabled = false; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.inLevel = false; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.wipePending = true; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.automap = true; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.menuOrConsole = true; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.paused = true; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.advanceDemo = true; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.singleTics = true; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.copyCheck = true; EXPECT_FALSE(ComputeThreadedTic(in));
	in = kOn; in.resizePending = true; EXPECT_FALSE(ComputeThreadedTic(in));
}

// [rc4l] Started in clock tic 11 and finished at once, it waits for clock tic 12: taken back inside 11, its result showed with the blend already at the slot's end and the view lurched a tic, then stepped back (queue #51).
TEST(ThreadedTic, ATicIsTakenBackOnTheBoundaryAfterTheOneItStartedIn)
{
	EXPECT_FALSE(ComputeTakeBackDue(true, 11, 11, 0));
	EXPECT_TRUE(ComputeTakeBackDue(true, 12, 11, 0));
	EXPECT_TRUE(ComputeTakeBackDue(true, 14, 11, 0));
}

TEST(ThreadedTic, AnUnfinishedTicIsNeverTakenBack)
{
	EXPECT_FALSE(ComputeTakeBackDue(false, 20, 11, 0));
	EXPECT_FALSE(ComputeTakeBackDue(false, 11, 11, 2));
}

// [Doruk-Aksoy] A client whose 9 ms tics missed the inline budget kept a tic owed for good after one hitch, a tic of input latency, since each slot took back one tic.
TEST(ThreadedTic, ATicStartedWithTicsOwedIsTakenBackAsSoonAsItFinishes)
{
	EXPECT_TRUE(ComputeTakeBackDue(true, 11, 11, 1));
	EXPECT_TRUE(ComputeTakeBackDue(true, 12, 11, 1));
}

// [Doruk-Aksoy] A 20 ms playsim beside 20 ms frames finished just after each frame's top and lost a third of the game's tics to the frame drawn first.
TEST(ThreadedTic, AFrameTopWaitsForATicAboutToFinishWhileTheGameIsBehind)
{
	using zx::gameloop::ComputeTakeBackWaitMs;
	EXPECT_DOUBLE_EQ(2.5, ComputeTakeBackWaitMs(true, 20.0, 20.5, 20.0));
	EXPECT_DOUBLE_EQ(10.0, ComputeTakeBackWaitMs(true, 12.0, 20.0, 20.0)) << "up to half a frame";
	EXPECT_EQ(0, ComputeTakeBackWaitMs(true, 11.5, 20.0, 20.0)) << "a frame drawn first costs less";
	EXPECT_EQ(0, ComputeTakeBackWaitMs(false, 20.0, 20.5, 20.0)) << "a game that keeps up draws";
	EXPECT_DOUBLE_EQ(2.0, ComputeTakeBackWaitMs(true, 21.5, 20.0, 20.0)) << "a tic a little late may be about to finish";
	EXPECT_EQ(0, ComputeTakeBackWaitMs(true, 22.5, 20.0, 20.0)) << "one well past its expected time may take any time";
	EXPECT_EQ(0, ComputeTakeBackWaitMs(true, 20.0, 20.5, 3.9)) << "short frames never wait";
	EXPECT_EQ(0, ComputeTakeBackWaitMs(true, 0.0, 0.0, 20.0)) << "no tic timed yet";
}

// [Doruk-Aksoy] Told by the last tic, costs that swing every other tic waited for the wrong tics and a Complex Doom fight gained nothing.
TEST(ThreadedTic, ATicIsExpectedToTakeTheTimeOfTheOneBeforeTheLast)
{
	zx::gameloop::TicTimes times;
	EXPECT_EQ(0, zx::gameloop::ComputeNextTicMs(times, 40.0)) << "one tic tells nothing of the next";
	for (int i = 0; i < 4; i++)
	{
		EXPECT_EQ(40.0, zx::gameloop::ComputeNextTicMs(times, 20.0));
		EXPECT_EQ(20.0, zx::gameloop::ComputeNextTicMs(times, 40.0));
	}
}

TEST(ThreadedTic, TheTicsNeitherRunInlineNorStartedAreOwed)
{
	using zx::gameloop::ComputeOwedAfterStart;
	EXPECT_EQ(0, ComputeOwedAfterStart(1, 0));
	EXPECT_EQ(1, ComputeOwedAfterStart(2, 0));
	EXPECT_EQ(0, ComputeOwedAfterStart(2, 1));
	EXPECT_EQ(2, ComputeOwedAfterStart(4, 1));
	EXPECT_EQ(0, ComputeOwedAfterStart(0, 0)) << "a frame with no tic due owes none";
}

// [Doruk-Aksoy] Taken back inside the slot, Net_TicsDue counts no time passed and could start nothing, and the copy then stepped back at the boundary (queue #51).
TEST(ThreadedTic, AnEarlyTakeBackRunsTheTicsOwedWhereTheNetLayerCountsFewer)
{
	using zx::gameloop::ComputeDueWithOwed;
	EXPECT_EQ(1, ComputeDueWithOwed(0, 1));
	EXPECT_EQ(2, ComputeDueWithOwed(2, 1));
	EXPECT_EQ(1, ComputeDueWithOwed(1, 0));
	EXPECT_EQ(0, ComputeDueWithOwed(0, 0));
}

// [rc4l] A frame holds only once its tic is due back and still running.
TEST(ThreadedTic, AFrameHoldsOnlyPastTheBoundaryWithTheTicStillRunning)
{
	EXPECT_FALSE(ComputeHeldFrame(false, 11, 11));
	EXPECT_TRUE(ComputeHeldFrame(false, 12, 11));
	EXPECT_FALSE(ComputeHeldFrame(true, 12, 11));
}

// [rc4l] nuts.wad with Complex Doom caught up 34 tics a frame, and each scanned and filled the render copy that only the last one's frame draws.
TEST(ThreadedTic, OnlyTheLastTicOfABatchIsDrawn)
{
	EXPECT_TRUE(zx::gameloop::ComputeTicDrawn(0));
	EXPECT_FALSE(zx::gameloop::ComputeTicDrawn(1));
	EXPECT_FALSE(zx::gameloop::ComputeTicDrawn(33));
	EXPECT_TRUE(zx::gameloop::ComputeTicDrawn(-1));   // [rc4l] a lone tic outside any batch
}

// [Doruk-Aksoy] A client below about 12 fps ran its game at about 55% speed, held to single player's three tics of input.
TEST(ThreadedTic, OnlySinglePlayerRunsTicsThreaded)
{
	EXPECT_TRUE(zx::gameloop::ComputeTicsRunThreaded(true, false, false));
	EXPECT_FALSE(zx::gameloop::ComputeTicsRunThreaded(true, true, false));
	EXPECT_FALSE(zx::gameloop::ComputeTicsRunThreaded(true, false, true));
	EXPECT_FALSE(zx::gameloop::ComputeTicsRunThreaded(false, false, false));
	// [Doruk-Aksoy] So a client keeps the net layer's backlog.
	EXPECT_EQ(34, zx::gameloop::ComputeTicBacklogLimit(34, zx::gameloop::ComputeTicsRunThreaded(true, true, false)));
	EXPECT_FALSE(zx::gameloop::ComputeTicsRunThreaded(zx::gameloop::ComputeGameThreadEnabled(true, true, true), true, false)) << "a threaded client is paced by the server too";
}

// [rc4l] A threaded game owed tics only as fast as real time made input, up to a second of it, so an overloaded fight answered the player later and later.
TEST(ThreadedTic, TheBacklogIsHeldToThreeTicsWhileTicsRunThreaded)
{
	EXPECT_EQ(zx::gameloop::kThreadedTicBacklog, zx::gameloop::ComputeTicBacklogLimit(34, true));
	EXPECT_EQ(34, zx::gameloop::ComputeTicBacklogLimit(34, false));
	EXPECT_EQ(2, zx::gameloop::ComputeTicBacklogLimit(2, true));
}

// [rc4l] Catch-up tics ran inline whatever they cost, and a Complex Doom fight's 40 ms tics froze the frame for each (queue #70).
TEST(ThreadedTic, CheapCatchUpRunsInlineAndExpensiveWaitsForTheGameThread)
{
	EXPECT_EQ(0, zx::gameloop::ComputeInlineCatchUp(0, 2.0, 6.0));
	EXPECT_EQ(2, zx::gameloop::ComputeInlineCatchUp(2, 2.0, 6.0));
	EXPECT_EQ(3, zx::gameloop::ComputeInlineCatchUp(5, 2.0, 6.0));
	EXPECT_EQ(0, zx::gameloop::ComputeInlineCatchUp(2, 40.0, 6.0));
	EXPECT_EQ(1, zx::gameloop::ComputeInlineCatchUp(3, 6.0, 6.0));
	// [rc4l] Before any tic has been timed, the whole backlog runs as it always did.
	EXPECT_EQ(4, zx::gameloop::ComputeInlineCatchUp(4, 0.0, 6.0));
}

// [Doruk-Aksoy] A held game ran tics anyway with fua_gamethread off, since only the threaded loop asked the hold.
TEST(ThreadedTic, AHeldGameRunsNoTicButAStepAskedFor)
{
	EXPECT_EQ(3, zx::gameloop::ComputeHeldTics(false, false, 3));
	EXPECT_EQ(0, zx::gameloop::ComputeHeldTics(true, false, 3));
	EXPECT_EQ(1, zx::gameloop::ComputeHeldTics(true, true, 3));
	EXPECT_EQ(0, zx::gameloop::ComputeHeldTics(true, true, 0));
}

// [Doruk-Aksoy] A client ran every tic inline on the main thread, so each frame carrying one missed a 144 Hz refresh.
TEST(ThreadedTic, AClientFrameTakesTheGameThreadWhenSwitchedOnInGameOrATicIsInFlight)
{
	EXPECT_TRUE(zx::gameloop::ComputeClientThreadedFrame(true, true, false));
	EXPECT_FALSE(zx::gameloop::ComputeClientThreadedFrame(true, false, false));
	EXPECT_FALSE(zx::gameloop::ComputeClientThreadedFrame(false, true, false));
	EXPECT_TRUE(zx::gameloop::ComputeClientThreadedFrame(false, false, true));
}

// [Doruk-Aksoy] A client switched off mid-game started its next tic on the game thread at every take-back, since only fua_gamethread was asked, so it never went back inline.
TEST(ThreadedTic, AClientSwitchedOffStartsNoMoreTicsOnTheGameThread)
{
	EXPECT_FALSE(zx::gameloop::ComputeGameThreadEnabled(true, true, false));
	EXPECT_TRUE(zx::gameloop::ComputeGameThreadEnabled(true, true, true));
	EXPECT_FALSE(zx::gameloop::ComputeGameThreadEnabled(false, true, true)) << "fua_gamethread off holds a client inline too";
	EXPECT_TRUE(zx::gameloop::ComputeGameThreadEnabled(true, false, false)) << "single player asks fua_gamethread alone";
	EXPECT_FALSE(zx::gameloop::ComputeGameThreadEnabled(false, false, true));
}

// [Doruk-Aksoy] A packet applied at a frame's top while a tic ran on the game thread would change the world under it, and one left on the socket until the tic's start lost its arrival time.
TEST(ThreadedTic, AClientParsesAtAFrameTopWithNoTicInFlightAndDefersBesideOne)
{
	using zx::gameloop::ClientPacketRead;
	EXPECT_EQ(ClientPacketRead::Parse, zx::gameloop::ComputeClientPacketRead(true, false));
	EXPECT_EQ(ClientPacketRead::Defer, zx::gameloop::ComputeClientPacketRead(true, true));
	EXPECT_EQ(ClientPacketRead::None, zx::gameloop::ComputeClientPacketRead(false, false));
	EXPECT_EQ(ClientPacketRead::None, zx::gameloop::ComputeClientPacketRead(false, true)) << "a client not in the game parses nothing, at the top or set aside";
}

namespace {
// [Doruk-Aksoy] How many of n starts each owing `owed` the catch-up takes at once.
int DrainedOf(zx::gameloop::DrainWindow &w, int n, int owed)
{
	int drained = 0;
	for (int i = 0; i < n; ++i)
		drained += zx::gameloop::ComputeDrainOwed(w, owed) ? 1 : 0;
	return drained;
}
}

// [Doruk-Aksoy] Owed tics are caught up at once after a hitch, and while what they owe falls, however slowly.
TEST(ThreadedTic, OwedTicsAreCaughtUpWhileTheCatchUpGains)
{
	using zx::gameloop::kDrainWindowStarts;
	zx::gameloop::DrainWindow w;
	EXPECT_EQ(0, DrainedOf(w, 3 * kDrainWindowStarts, 0)) << "nothing owed, nothing to catch up";
	EXPECT_EQ(kDrainWindowStarts, DrainedOf(w, kDrainWindowStarts, 3)) << "a hitch's first window, after one owing nothing";
	EXPECT_EQ(kDrainWindowStarts, DrainedOf(w, kDrainWindowStarts, 2)) << "a window owing less";
	EXPECT_EQ(kDrainWindowStarts, DrainedOf(w, kDrainWindowStarts, 1)) << "and less again";
	EXPECT_FALSE(w.held);
}

// [Doruk-Aksoy] A catch-up owing at most starts of two windows with no fall is held, then tried again after its hold, where a client owing tics half the time catches up throughout.
TEST(ThreadedTic, ACatchUpThatGainsNothingIsHeldThenTriedAgain)
{
	using zx::gameloop::kDrainWindowStarts;
	using zx::gameloop::kDrainRetryStarts;
	zx::gameloop::DrainWindow w;
	EXPECT_EQ(kDrainWindowStarts, DrainedOf(w, kDrainWindowStarts, 1));
	EXPECT_EQ(kDrainWindowStarts - 1, DrainedOf(w, kDrainWindowStarts, 1)) << "held at the second window's end";
	EXPECT_TRUE(w.held);
	EXPECT_EQ(0, DrainedOf(w, kDrainRetryStarts - 1, 1)) << "its tics taken back once a slot";
	EXPECT_TRUE(zx::gameloop::ComputeDrainOwed(w, 1)) << "tried again";
	EXPECT_FALSE(w.held);

	zx::gameloop::DrainWindow half;
	for (int i = 0; i < 6 * kDrainWindowStarts; ++i)
		EXPECT_EQ(i % 2 == 0, zx::gameloop::ComputeDrainOwed(half, i % 2 == 0 ? 1 : 0));
	EXPECT_FALSE(half.held) << "a client owing tics half the time, as DnD's did";

	zx::gameloop::DrainWindow rising;
	EXPECT_EQ(kDrainWindowStarts, DrainedOf(rising, kDrainWindowStarts, 1));
	EXPECT_EQ(kDrainWindowStarts - 1, DrainedOf(rising, kDrainWindowStarts, 2)) << "owing more is no gain";
	EXPECT_TRUE(rising.held);

	zx::gameloop::DrainWindow few;
	EXPECT_EQ(kDrainWindowStarts, DrainedOf(few, kDrainWindowStarts, 1));
	for (int i = 0; i < kDrainWindowStarts; ++i)
		zx::gameloop::ComputeDrainOwed(few, i < zx::gameloop::kDrainStuckStarts - 1 ? 1 : 0);
	EXPECT_FALSE(few.held) << "a second window owing on fewer starts than a stuck one";
}

namespace {
// [Doruk-Aksoy] Starts owing a tic until the catch-up holds, then the starts it stays held, from a window already stuck once.
int HeldStartsAfterStuck(zx::gameloop::DrainWindow &w)
{
	while (zx::gameloop::ComputeDrainOwed(w, 1)) {}
	int held = 0;
	while (!zx::gameloop::ComputeDrainOwed(w, 1))
		++held;
	return held;
}
}

// [Doruk-Aksoy] A client that never drains holds twice as long after each failed retry, up to its cap, so its fill-bound windows grow rarer; a window owing little starts the holds over.
TEST(ThreadedTic, AHoldDoublesWithEachFailedRetryUntilTheBacklogClears)
{
	using zx::gameloop::kDrainRetryStarts;
	using zx::gameloop::kDrainWindowStarts;
	zx::gameloop::DrainWindow w;
	DrainedOf(w, kDrainWindowStarts, 1);
	EXPECT_EQ(kDrainRetryStarts - 1, HeldStartsAfterStuck(w)) << "the first hold, the start that ends it draining";
	EXPECT_EQ(2 * kDrainRetryStarts - 1, HeldStartsAfterStuck(w)) << "a retry stuck again holds twice as long";
	EXPECT_EQ(4 * kDrainRetryStarts - 1, HeldStartsAfterStuck(w));
	EXPECT_EQ(8 * kDrainRetryStarts - 1, HeldStartsAfterStuck(w));
	EXPECT_EQ(8 * kDrainRetryStarts - 1, HeldStartsAfterStuck(w)) << "capped at kDrainMaxDoublings";
	EXPECT_EQ(5, w.holds);

	zx::gameloop::DrainWindow cleared;
	DrainedOf(cleared, kDrainWindowStarts, 1);
	HeldStartsAfterStuck(cleared);
	HeldStartsAfterStuck(cleared);
	EXPECT_EQ(2, cleared.holds);
	DrainedOf(cleared, 2 * kDrainWindowStarts, 0);
	EXPECT_EQ(0, cleared.holds) << "a window owing nothing clears the count";
	DrainedOf(cleared, kDrainWindowStarts, 1);
	EXPECT_EQ(kDrainRetryStarts - 1, HeldStartsAfterStuck(cleared)) << "so the next hold is the first again";
}
