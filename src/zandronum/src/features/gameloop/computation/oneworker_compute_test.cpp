// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gameloop/computation/oneworker_compute.h"

#include <gtest/gtest.h>

using namespace zx::gameloop;

namespace {

// [Doruk-Aksoy] A game whose tics start one after another, each a playsim and what the handoff adds, or a slot apart when it keeps up.
struct Game
{
	OneWorker s;
	double ms = 0;
	int gametic = 0, behind = 0;

	bool Start(double playsimMs, double handoffMs)
	{
		const double cycle = playsimMs + handoffMs;
		ms += cycle > kTicSlotMs ? cycle : kTicSlotMs;
		++gametic;
		return ComputeOneWorker(s, { (int)(ms / kTicSlotMs + 1e-6) + behind, gametic, playsimMs });
	}

	// [Doruk-Aksoy] The starts until one worker is as asked, or -1 after `most`.
	int Until(bool on, double playsimMs, double handoffMs, int most)
	{
		for (int i = 1; i <= most; i++) if (Start(playsimMs, handoffMs) == on) return i;
		return -1;
	}
};

} // namespace

TEST(OneWorker, APlaysimOverItsBudgetSwitchesToOneWorkerInTwoSeconds)
{
	Game g;
	const int starts = g.Until(true, 29.6, 3.6, 200);
	EXPECT_GT(starts, kPaceWindowSlots);
	EXPECT_LE(starts, 2 * kPaceWindowSlots + 2);
}

TEST(OneWorker, AGameSteadilyBehindKeepsItsWorkers)
{
	Game g;
	g.behind = 1;
	EXPECT_EQ(-1, g.Until(true, 15.0, 4.0, 2000));
	// [Doruk-Aksoy] A costly tic that still fits its slot loses none either.
	EXPECT_EQ(-1, g.Until(true, 24.5, 4.0, 2000));
}

TEST(OneWorker, OneHitchKeepsItsWorkers)
{
	Game g;
	EXPECT_EQ(-1, g.Until(true, 24.4, 4.0, 50));
	g.ms += 10 * kTicSlotMs;
	EXPECT_EQ(-1, g.Until(true, 24.4, 4.0, 2000));
}

TEST(OneWorker, TicsLostToLongFramesOrACheapPlaysimDoNotCount)
{
	EXPECT_TRUE(ComputeLosingTics(35, 30, 29.6));
	EXPECT_FALSE(ComputeLosingTics(35, 35, 29.6));
	EXPECT_FALSE(ComputeLosingTics(35, 36, 29.6));
	EXPECT_FALSE(ComputeLosingTics(35, 30, 24.0));
	EXPECT_FALSE(ComputeLosingTics(35, 15, 29.6));
}

TEST(OneWorker, TheWorkersComeBackOnlyWithRoomForTheirCost)
{
	EXPECT_FALSE(ComputeRoomForWorkers(23.9));
	EXPECT_FALSE(ComputeRoomForWorkers(19.3));
	EXPECT_TRUE(ComputeRoomForWorkers(19.2));
	Game g;
	ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 200));
	// [Doruk-Aksoy] Caught up at one worker, but too costly for the rest.
	EXPECT_EQ(-1, g.Until(false, 23.9, 4.0, 2000));
	const int starts = g.Until(false, 18.0, 4.0, 200);
	EXPECT_GT(starts, kPaceWindowSlots);
	EXPECT_LE(starts, 2 * kPaceWindowSlots + 2);
}

TEST(OneWorker, ASwitchBackThatFailsSoonDoublesTheNextWaitUpToALimit)
{
	Game g;
	int last = 0;
	for (int i = 0; i <= kPaceMaxDoublings + 1; i++)
	{
		ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 200)) << i;
		const int doublings = i < kPaceMaxDoublings ? i : kPaceMaxDoublings;
		EXPECT_EQ(doublings, g.s.doublings) << i;
		const int wait = g.Until(false, 15.0, 4.0, 2000);
		EXPECT_NEAR((kPaceWindows << doublings) * kPaceWindowSlots, wait, kPaceWindowSlots) << i;
		EXPECT_GE(wait, last) << i;
		last = wait;
	}
	// [Doruk-Aksoy] One that lasted starts over at the shortest wait.
	EXPECT_EQ(-1, g.Until(true, 15.0, 4.0, (kPaceRetryWindows + 1) * kPaceWindowSlots));
	ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 200));
	EXPECT_EQ(0, g.s.doublings);
}

TEST(OneWorker, InlineTicsEndTheWindowAndKeepTheChoice)
{
	Game g;
	g.Until(true, 29.6, 3.6, 50);
	ASSERT_FALSE(g.s.on);
	EXPECT_EQ(1, g.s.inRow);
	ComputeOneWorkerInline(g.s);
	// [Doruk-Aksoy] The time that passed inline is in no window.
	g.ms += 1000 * kTicSlotMs;
	EXPECT_GT(g.Until(true, 29.6, 3.6, 200), kPaceWindowSlots);
	ComputeOneWorkerInline(g.s);
	EXPECT_TRUE(g.Start(29.6, 3.6));
}
