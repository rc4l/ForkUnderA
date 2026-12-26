// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gameloop/computation/oneworker_compute.h"

#include <gtest/gtest.h>

using namespace zx::gameloop;

namespace {

// [Doruk-Aksoy] A game whose tics start one after another, each a playsim and what the handoff adds, or a slot apart when it keeps up, and whose playsim beside one worker takes `gain` of its time beside all.
struct Game
{
	OneWorker s;
	double ms = 0;
	double gain = 0.8;
	bool one = false;
	int gametic = 0, behind = 0;

	bool Start(double allMs, double handoffMs)
	{
		const double playsimMs = one ? allMs * gain : allMs;
		const double cycle = playsimMs + handoffMs;
		ms += cycle > kTicSlotMs ? cycle : kTicSlotMs;
		++gametic;
		one = ComputeOneWorker(s, { (int)(ms / kTicSlotMs + 1e-6) + behind, gametic, playsimMs, ms });
		return one;
	}

	// [Doruk-Aksoy] The starts until `done`, or -1 after `most`.
	template <class F> int While(F done, double allMs, double handoffMs, int most)
	{
		for (int i = 1; i <= most; i++)
		{
			Start(allMs, handoffMs);
			if (done()) return i;
		}
		return -1;
	}
	// [Doruk-Aksoy] The starts until one worker is kept or let go as asked, a trial being neither.
	int Until(bool on, double allMs, double handoffMs, int most)
	{
		return While([&] { return s.on == on; }, allMs, handoffMs, most);
	}
	int UntilTrial(double allMs, double handoffMs, int most)
	{
		return While([&] { return s.trying; }, allMs, handoffMs, most);
	}
	int UntilVerdict(double allMs, double handoffMs, int most)
	{
		return While([&] { return !s.trying; }, allMs, handoffMs, most);
	}
};

} // namespace

TEST(OneWorker, APlaysimOverItsBudgetTriesOneWorkerInTwoSecondsAndKeepsItWhereItHelps)
{
	Game g;
	const int starts = g.UntilTrial(29.6, 3.6, 200);
	EXPECT_GT(starts, kPaceWindowSlots);
	EXPECT_LE(starts, 2 * kPaceWindowSlots + 2);
	EXPECT_FALSE(g.s.on);
	EXPECT_EQ(kTrialTics, g.UntilVerdict(29.6, 3.6, 200));
	EXPECT_TRUE(g.s.on);
	EXPECT_TRUE(g.one);
	EXPECT_NEAR(kTicSlotMs / 33.2, g.s.share, 0.01);
}

TEST(OneWorker, ATrialSwapsBlocksSoBothSidesSeeTheSameLoad)
{
	int one = 0, sum = 0;
	for (int i = 0; i < kTrialTics; i++)
	{
		one += ComputeTrialOne(i) ? 1 : 0;
		sum += ComputeTrialOne(i) ? i : -i;
	}
	EXPECT_EQ(kTrialTics / 2, one);
	EXPECT_EQ(0, sum);
	EXPECT_TRUE(ComputeTrialOne(0));
	EXPECT_FALSE(ComputeTrialOne(kTrialBlockTics));
	EXPECT_FALSE(ComputeTrialOne(2 * kTrialBlockTics));
	EXPECT_TRUE(ComputeTrialOne(3 * kTrialBlockTics));
	// [Doruk-Aksoy] A load that falls by a third through the trial is no gain.
	Game g;
	g.gain = 1;
	ASSERT_NE(-1, g.UntilTrial(45.0, 3.6, 200));
	for (int i = 0; g.s.trying; i++) g.Start(45.0 - 15.0 * i / kTrialTics, 3.6);
	EXPECT_FALSE(g.s.on);
	EXPECT_EQ(1, g.s.failures);
}

TEST(OneWorker, ATrialWithNoGainGivesTheWorkersBackAndDoublesTheNextWaitUpToALimit)
{
	Game g;
	g.gain = 0.94;
	for (int i = 0; i <= kPaceMaxDoublings + 1; i++)
	{
		const int doublings = i - 1 < kPaceMaxDoublings ? i - 1 : kPaceMaxDoublings;
		const int before = g.gametic, clock = (int)(g.ms / kTicSlotMs);
		ASSERT_NE(-1, g.UntilTrial(29.6, 3.6, 5000)) << i;
		const int slots = (int)(g.ms / kTicSlotMs) - clock;
		EXPECT_GT(g.gametic, before);
		if (i > 0)
		{
			EXPECT_NEAR(((kPaceRetryWindows << doublings) + kPaceWindows) * kPaceWindowSlots, slots, (kPaceRetryWindows << doublings) + kPaceWindowSlots) << i;
		}
		ASSERT_NE(-1, g.UntilVerdict(29.6, 3.6, 200)) << i;
		EXPECT_FALSE(g.s.on) << i;
		EXPECT_FALSE(g.one) << i;
	}
	// [Doruk-Aksoy] One that helps clears the failures.
	g.gain = 0.8;
	ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 5000));
	EXPECT_EQ(0, g.s.failures);
	EXPECT_EQ(0, g.s.hold);
}

TEST(OneWorker, ATrialTheGameKeepsUpInTellsNothing)
{
	Game g;
	ASSERT_NE(-1, g.UntilTrial(29.6, 3.6, 200));
	ASSERT_NE(-1, g.UntilVerdict(15.0, 4.0, 200));
	EXPECT_FALSE(g.s.on);
	EXPECT_EQ(0, g.s.hold);
	EXPECT_EQ(0, g.s.failures);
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
	ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 300));
	// [Doruk-Aksoy] Caught up at one worker, but too costly for the rest.
	EXPECT_EQ(-1, g.Until(false, 29.6, 4.0, 2000));
	const int starts = g.Until(false, 22.0, 4.0, 200);
	EXPECT_GT(starts, kPaceWindowSlots);
	EXPECT_LE(starts, 2 * kPaceWindowSlots + 2);
}

TEST(OneWorker, ASwitchBackThatFailsSoonDoublesTheNextWaitUpToALimit)
{
	Game g;
	int last = 0;
	for (int i = 0; i <= kPaceMaxDoublings + 1; i++)
	{
		ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 300)) << i;
		const int doublings = i < kPaceMaxDoublings ? i : kPaceMaxDoublings;
		EXPECT_EQ(doublings, g.s.doublings) << i;
		const int wait = g.Until(false, 15.0, 4.0, 2000);
		EXPECT_NEAR((kPaceWindows << doublings) * kPaceWindowSlots, wait, kPaceWindowSlots) << i;
		EXPECT_GE(wait, last) << i;
		last = wait;
	}
	// [Doruk-Aksoy] One that lasted starts over at the shortest wait.
	EXPECT_EQ(-1, g.Until(true, 15.0, 4.0, (kPaceRetryWindows + 1) * kPaceWindowSlots));
	ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 300));
	EXPECT_EQ(0, g.s.doublings);
}

TEST(OneWorker, InlineTicsEndTheWindowOrTheTrialAndKeepTheChoice)
{
	Game g;
	g.Until(true, 29.6, 3.6, 50);
	ASSERT_FALSE(g.s.on);
	EXPECT_EQ(1, g.s.inRow);
	ComputeOneWorkerInline(g.s);
	// [Doruk-Aksoy] The time that passed inline is in no window.
	g.ms += 1000 * kTicSlotMs;
	EXPECT_GT(g.UntilTrial(29.6, 3.6, 200), kPaceWindowSlots);
	g.Start(29.6, 3.6);
	ComputeOneWorkerInline(g.s);
	EXPECT_FALSE(g.Start(29.6, 3.6));
	EXPECT_FALSE(g.s.trying);
	ASSERT_NE(-1, g.Until(true, 29.6, 3.6, 300));
	ComputeOneWorkerInline(g.s);
	EXPECT_TRUE(g.Start(29.6, 3.6));
}
