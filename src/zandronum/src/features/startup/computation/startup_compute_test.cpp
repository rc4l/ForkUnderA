// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/startup/computation/startup_compute.h"

#include <gtest/gtest.h>

using namespace zx::startup;

namespace {

TEST(StartupBeat, TheWindowAnswersEveryFewMillisecondsAndALineComesEachSecond)
{
	Pulse pulse;
	int pumps = 0, lines = 0;
	for (unsigned ms = 1000; ms < 4000; ms++)
	{
		const BeatDue due = ComputeBeat(pulse, "Loading textures", ms);
		pumps += due.pump;
		lines += due.say;
	}
	EXPECT_EQ(pumps, 60);
	EXPECT_EQ(lines, 2);
}

TEST(StartupBeat, AnotherStepSaysNothingUntilItHasRunASecondItself)
{
	Pulse pulse;
	ComputeBeat(pulse, "Loading textures", 100);
	EXPECT_FALSE(ComputeBeat(pulse, "Loading actors", 1500).say);
	EXPECT_FALSE(ComputeBeat(pulse, "Loading actors", 2499).say);
	EXPECT_TRUE(ComputeBeat(pulse, "Loading actors", 2500).say);
	EXPECT_FALSE(ComputeBeat(pulse, "Loading actors", 2501).say);
}

TEST(StartupBeat, AClockThatWrapsKeepsItsPace)
{
	Pulse pulse;
	ComputeBeat(pulse, "Loading actors", 0xFFFFFFF0u);
	EXPECT_FALSE(ComputeBeat(pulse, "Loading actors", 5).pump);
	EXPECT_TRUE(ComputeBeat(pulse, "Loading actors", 40).pump);
}

TEST(StartupBeatLine, SaysHowFarItIs)
{
	EXPECT_EQ(ComputeBeatLine("Loading textures", 1200, 5600), "Loading textures: 1200 of 5600");
	EXPECT_EQ(ComputeBeatLine("Loading textures", 5600, 5600), "Loading textures: 5600 so far");
	EXPECT_EQ(ComputeBeatLine("Loading actors", 0, 0), "Loading actors: 0 so far");
}

TEST(StartupClock, OnlyTheMissingPartOf55MillisecondsIsWaitedFor)
{
	EXPECT_EQ(ComputeClockTicksLeft(0, 10000000), 550000);
	EXPECT_EQ(ComputeClockTicksLeft(500000, 10000000), 50000);
	EXPECT_EQ(ComputeClockTicksLeft(550000, 10000000), 0);
	EXPECT_EQ(ComputeClockTicksLeft(90000000, 10000000), 0);
}

TEST(StartupClock, TheRateIsTheTimeOverTheCycles)
{
	EXPECT_DOUBLE_EQ(ComputeSecondsPerCycle(5000000, 10000000, 2000000000), 0.25e-9);
	EXPECT_EQ(ComputeSecondsPerCycle(5000000, 10000000, 0), 0);
	EXPECT_EQ(ComputeSecondsPerCycle(5000000, 0, 100), 0);
}

} // namespace
