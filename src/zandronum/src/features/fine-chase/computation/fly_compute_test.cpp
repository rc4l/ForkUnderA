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
	// [Doruk-Aksoy] Unseen for a while it starts level.
	EXPECT_EQ(ComputeBank(bank, 0, most, 500).lean, 0);
}
