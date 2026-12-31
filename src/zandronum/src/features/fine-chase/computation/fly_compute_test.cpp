// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/fly_compute.h"
#include "features/fine-chase/computation/steer_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>

using namespace zx::finechase;

namespace { const int64_t kUnits = 65536; }

TEST(FineChaseFly, ClimbsInOneSmoothCurve)
{
	for (const int64_t goal : { 300 * kUnits, -300 * kUnits })
	{
		const int64_t most = 4 * kUnits;
		int64_t z = 0, climb = 0, fastest = 0;
		int tics = 0;
		while ((std::abs(goal - z) > kUnits || std::abs(climb) > kUnits / 4) && tics < 400)
		{
			const int64_t next = ComputeClimb(climb, goal - z, most);
			EXPECT_LE(std::abs(next - climb), most / 8);
			climb = next;
			z += climb;
			fastest = std::max(fastest, std::abs(climb));
			// [Doruk-Aksoy] Hardly past it.
			EXPECT_LT(std::abs(z), std::abs(goal) + 4 * kUnits);
			tics++;
		}
		EXPECT_EQ(fastest, most);
		EXPECT_LT(tics, 150);
	}
	EXPECT_EQ(ComputeClimb(0, 0, 0), 0);
}

TEST(FineChaseFly, ClimbsNoFasterThanItHasTo)
{
	EXPECT_EQ(ComputeClimbMost(300, 60, 3, 18), 5);
	EXPECT_EQ(ComputeClimbMost(-300, 60, 3, 18), 5);
	EXPECT_EQ(ComputeClimbMost(300, 600, 3, 18), 3);
	EXPECT_EQ(ComputeClimbMost(300, 0, 3, 18), 18);
	EXPECT_EQ(ComputeClimbMost(300, -5, 3, 18), 18);
	EXPECT_EQ(ComputeClimbTics(400, 4), 88);
	EXPECT_EQ(ComputeClimbTics(8, 4), 0);
	EXPECT_EQ(ComputeClimbTics(40, 0), 28);
	EXPECT_EQ(ComputeClimbTics(1000000, 4), kMostClimbTics);
}

TEST(FineChaseFly, DivesDownASlopeAndIsThereInTime)
{
	const int64_t slowest = 3 * kUnits, fastest = 18 * kUnits, height = 216 * kUnits;
	for (const int tics : { 47, 80, 130 })
	{
		int64_t z = height, climb = 0;
		const int due = ComputeClimbTics(tics, 1);
		for (int tic = 0; tic < tics; tic++)
		{
			climb = ComputeClimb(climb, -z, ComputeClimbMost(z, due - tic, slowest, fastest));
			z += climb;
			// [Doruk-Aksoy] Not down at once and level from there on.
			if (tic == tics / 3)
			{
				EXPECT_GT(z, height * 2 / 5) << tics;
			}
		}
		EXPECT_LT(std::abs(z), 16 * kUnits) << tics;
	}
}

TEST(FineChaseFly, KeepsBetweenFloorAndCeiling)
{
	EXPECT_EQ(ComputeFlyHeight(100, 0, 1000, 50, 8), 100);
	EXPECT_EQ(ComputeFlyHeight(100, 200, 1000, 50, 8), 208);
	EXPECT_EQ(ComputeFlyHeight(990, 0, 1000, 50, 8), 942);
	// [Doruk-Aksoy] A gap with less room than the margins, and one with none at all.
	EXPECT_EQ(ComputeFlyHeight(990, 200, 260, 50, 8), 208);
	EXPECT_EQ(ComputeFlyHeight(990, 200, 252, 50, 8), 202);
	EXPECT_EQ(ComputeFlyHeight(990, 200, 210, 50, 8), 200);
}

TEST(FineChaseFly, DivesFromMidRangeOnly)
{
	EXPECT_TRUE(ComputeDives(300, 128, true));
	EXPECT_FALSE(ComputeDives(300, 128, false));
	EXPECT_FALSE(ComputeDives(300, 0, true));
	EXPECT_FALSE(ComputeDives(100, 128, true));
	EXPECT_FALSE(ComputeDives(600, 128, true));
}

TEST(FineChaseFly, DivesUntilItIsThere)
{
	EXPECT_EQ(ComputeDiveTics(600, 6), 110);
	EXPECT_EQ(ComputeDiveTics(6000, 6), kMostDiveTics);
	EXPECT_EQ(ComputeDiveTics(50, 0), 60);
}

TEST(FineChaseFly, PeelsOffUntilItCanDiveAgain)
{
	const int64_t cruise = 160 * 16;
	EXPECT_FALSE(ComputePeels(0, 0, false));
	EXPECT_FALSE(ComputePeels(0, 0, true));
	EXPECT_TRUE(ComputePeels(cruise, cruise, false));
	EXPECT_FALSE(ComputePeels(cruise * 3 / 2, cruise, false));
	EXPECT_TRUE(ComputePeels(cruise * 3 / 2, cruise, true));
	EXPECT_FALSE(ComputePeels(cruise * 2, cruise, true));
	// [Doruk-Aksoy] Wherever it no longer flies off it can dive.
	for (int64_t distance = 0; distance < cruise * 4; distance += 16)
		EXPECT_TRUE(ComputePeels(distance, cruise, false) || ComputeDives(distance, cruise, true));
}

TEST(FineChaseFly, FliesOffWhereThereIsRoom)
{
	const uint32_t eighth = 1u << 29;
	EXPECT_EQ(ComputePeelWay(0), 0u);
	EXPECT_EQ(ComputePeelWay(1), eighth);
	EXPECT_EQ(ComputePeelWay(2), 0u - eighth);
	EXPECT_EQ(ComputePeelWay(6), 0u - 3 * eighth);
	EXPECT_EQ(ComputePeelWay(7), 4 * eighth);
	EXPECT_EQ(ComputePeelPick({ 500, 900, 900, 900, 900, 900, 900, 900 }, 400), 0);
	EXPECT_EQ(ComputePeelPick({ 50, 90, 500, 900, 900, 900, 900, 900 }, 400), 2);
	EXPECT_EQ(ComputePeelPick({ 50, 90, 80, 300, 20, 300, 10, 100 }, 400), 3);
}

TEST(FineChaseFly, LeansIntoATurnAndLevelsOut)
{
	const int32_t most = 30 * (int32_t)kDegree;
	Bank bank;
	int32_t last = 0, biggest = 0;
	// [Doruk-Aksoy] Turned in steps of four tics, as an undrawn glide has it.
	for (int tic = 0; tic < 70; tic++)
	{
		bank = ComputeBank(bank, tic % 4 == 0 ? 48 * (int32_t)kDegree : 0, most, tic);
		biggest = std::max(biggest, std::abs(bank.lean - last));
		last = bank.lean;
		EXPECT_LE(bank.lean, most);
	}
	EXPECT_GT(bank.lean, most * 2 / 3);
	EXPECT_LT(biggest, 4 * (int32_t)kDegree);
	EXPECT_NE(bank.before, bank.lean);
	for (int tic = 70; tic < 170; tic++)
		bank = ComputeBank(bank, 0, most, tic);
	EXPECT_LT(std::abs(bank.lean), (int32_t)kDegree);
	for (int tic = 170; tic < 200; tic++)
		bank = ComputeBank(bank, -20 * (int32_t)kDegree, most, tic);
	EXPECT_LT(bank.lean, -most / 2);
	// [Doruk-Aksoy] Turned round the other way at once, it still swings over evenly.
	for (int tic = 200; tic < 240; tic++)
	{
		bank = ComputeBank(bank, 60 * (int32_t)kDegree, most, tic);
		EXPECT_LE(bank.lean - bank.before, most / 10);
	}
	EXPECT_GT(bank.lean, most * 2 / 3);
	// [Doruk-Aksoy] Unseen for a while it starts level.
	EXPECT_EQ(ComputeBank(bank, 0, most, 500).lean, 0);
}
