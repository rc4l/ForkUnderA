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

TEST(FineChaseFly, GathersATurnLeansWithItAndEasesOut)
{
	const int tics = 4;
	const int32_t degree = (int32_t)kDegree, most = 12 * degree, lean = 45 * degree;
	for (const int corner : { 30, -90, 170 })
	{
		int32_t apart = corner * degree, spin = 0;
		Bank bank;
		uint32_t facing = 0;
		double leaning = 0;
		int tic = 0;
		for (; apart != 0 && tic < 200; )
		{
			const int32_t next = ComputeSpin(spin, apart, most, tics);
			EXPECT_LE(std::abs(next - spin), 3 * degree + 1) << "no jerk into or out of the turn of " << corner;
			spin = next;
			for (int k = 0; k < tics; k++)
			{
				bank = ComputeBank(bank, facing += (uint32_t)spin, lean, tic++);
				if (std::abs(bank.lean) > std::abs(corner) * degree / 12 && (bank.lean < 0) == (corner < 0))
					leaning += std::abs((double)spin);
			}
			apart = std::abs(apart - spin * tics) < tics ? 0 : apart - spin * tics;
			EXPECT_TRUE(apart == 0 || (apart < 0) == (corner < 0)) << "never past it";
		}
		EXPECT_LT(tic, 48) << corner;
		EXPECT_GT(leaning, 0.7 * std::abs(corner) * degree) << "it leans while it turns, not after, by " << corner;
	}
	// [Doruk-Aksoy] Turning the wrong way it slows down first.
	EXPECT_EQ(ComputeSpin(-6 * degree, 90 * degree, most, tics), -3 * degree);
	EXPECT_EQ(ComputeSpin(9 * degree, 8 * degree, most, tics), 2 * degree);
	EXPECT_EQ(ComputeSpin(0, 0, most, tics), 0);
}

TEST(FineChaseFly, FacesAlongANarrowGapNotAtThePointBesideIt)
{
	EXPECT_EQ(ComputeFlyFacing(2, 180 * kDegree), 1u << 30);
	EXPECT_EQ(ComputeFlyFacing(0, 180 * kDegree), 0u);
	EXPECT_EQ(ComputeFlyFacing(8, 180 * kDegree), 180 * kDegree);
}

TEST(FineChaseFly, LeansIntoATurnAndLevelsOut)
{
	const int32_t most = 30 * (int32_t)kDegree;
	Bank bank;
	uint32_t facing = 0;
	int32_t last = 0, biggest = 0;
	// [Doruk-Aksoy] Turned in steps of four tics, as an undrawn glide has it.
	for (int tic = 0; tic < 70; tic++)
	{
		bank = ComputeBank(bank, facing += tic % 4 == 0 ? 48 * kDegree : 0, most, tic);
		biggest = std::max(biggest, std::abs(bank.lean - last));
		EXPECT_EQ(bank.before, last);
		last = bank.lean;
		EXPECT_LE(bank.lean, most);
	}
	EXPECT_GT(bank.lean, most * 2 / 3);
	EXPECT_LT(biggest, 4 * (int32_t)kDegree);
	for (int tic = 70; tic < 170; tic++)
		bank = ComputeBank(bank, facing, most, tic);
	EXPECT_LT(std::abs(bank.lean), (int32_t)kDegree);
	for (int tic = 170; tic < 200; tic++)
		bank = ComputeBank(bank, facing -= 20 * kDegree, most, tic);
	EXPECT_LT(bank.lean, -most / 2);
	// [Doruk-Aksoy] Turned round the other way at once, it still swings over evenly.
	for (int tic = 200; tic < 240; tic++)
	{
		bank = ComputeBank(bank, facing += 60 * kDegree, most, tic);
		EXPECT_LE(bank.lean - bank.before, most / 10);
	}
	EXPECT_GT(bank.lean, most * 2 / 3);
	// [Doruk-Aksoy] Unseen for a while it starts level.
	EXPECT_EQ(ComputeBank(bank, facing, most, 239 + kMostUndrawnTics + 1).lean, 0);
	EXPECT_EQ(ComputeBank(bank, facing, most, 200).lean, 0) << "a map begun again";
	EXPECT_NE(ComputeBank(bank, facing, most, 239 + kMostUndrawnTics).lean, 0);
}

TEST(FineChaseFly, LeansTheSameWhereTicsGoUndrawn)
{
	const int32_t most = 30 * (int32_t)kDegree;
	Bank every, some;
	for (int tic = 0; tic <= 60; tic++)
	{
		// [Doruk-Aksoy] Through north, where its angle starts over.
		const uint32_t facing = 300 * kDegree + (uint32_t)tic * 4 * kDegree;
		every = ComputeBank(every, facing, most, tic);
		if (tic % 3 == 0)
		{
			some = ComputeBank(some, facing, most, tic);
			EXPECT_EQ(some.lean, every.lean) << tic;
			EXPECT_EQ(some.before, every.before) << tic;
		}
	}
	EXPECT_GT(some.lean, most / 2);
}
