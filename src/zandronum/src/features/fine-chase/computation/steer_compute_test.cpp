// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/steer_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <set>

using namespace zx::finechase;

namespace {

uint32_t Deg(int degrees) { return (uint32_t)(int32_t)(degrees * (int64_t)kDegree); }

} // namespace

TEST(FineChaseSteer, ApartIsTheShortWayRound)
{
	EXPECT_EQ(ComputeApart(Deg(10), Deg(30)), Deg(20));
	EXPECT_EQ(ComputeApart(Deg(30), Deg(10)), Deg(20));
	EXPECT_EQ(ComputeApart(Deg(-5), Deg(5)), Deg(10));
	EXPECT_EQ(ComputeApart(0, 0x80000000u), 0x80000000u);
}

TEST(FineChaseSteer, AwayIsTheTrueDistanceEveryWay)
{
	EXPECT_EQ(ComputeAway(0, 0), 0);
	EXPECT_EQ(ComputeAway(-9600, 0), 9600);
	EXPECT_EQ(ComputeAway(3 * 1600, -4 * 1600), 5 * 1600);
	EXPECT_EQ(ComputeAway(INT64_C(3) << 30, INT64_C(4) << 30), INT64_C(5) << 30);
}

TEST(FineChaseSteer, TurnsAtMostSoMuchTheShortWay)
{
	EXPECT_EQ(ComputeTurned(Deg(0), Deg(90), Deg(20)), Deg(20));
	EXPECT_EQ(ComputeTurned(Deg(90), Deg(0), Deg(20)), Deg(70));
	EXPECT_EQ(ComputeTurned(Deg(5), Deg(-10), Deg(10)), Deg(-5));
	EXPECT_EQ(ComputeTurned(Deg(80), Deg(90), Deg(20)), Deg(90));
}

TEST(FineChaseSteer, StridesLessTheMoreItMustTurn)
{
	EXPECT_EQ(ComputeStride(0), 256);
	EXPECT_EQ(ComputeStride(Deg(45)), 256);
	EXPECT_EQ(ComputeStride(Deg(120)), 0);
	EXPECT_EQ(ComputeStride(Deg(170)), 0);
	const int half = ComputeStride(Deg(82));
	EXPECT_GT(half, 100);
	EXPECT_LT(half, 156);
}

TEST(FineChaseSteer, SlowsNearAPointItCannotTurnTo)
{
	// [Doruk-Aksoy] Facing it within a turn, or far from it, nothing slows it.
	EXPECT_EQ(ComputeStrideNear(Deg(10), Deg(10), 1, 100), 256);
	EXPECT_EQ(ComputeStrideNear(Deg(40), Deg(10), 500, 100), 256);
	EXPECT_EQ(ComputeStrideNear(Deg(40), 0, 1, 100), 256);
	// [Doruk-Aksoy] Four turns away and one step off, a fifth.
	EXPECT_EQ(ComputeStrideNear(Deg(40), Deg(10), 100, 100), 51);
	EXPECT_EQ(ComputeStrideNear(Deg(40), Deg(10), -3, 100), 0);
	EXPECT_EQ(ComputeStrideNear(Deg(130), Deg(10), 1300, 100), 0);
}

TEST(FineChaseSteer, SwayIsSmoothBoundedAndEachWalkersOwn)
{
	const int32_t most = 14 * (int32_t)kDegree;
	std::set<int32_t> starts;
	for (uint32_t seed = 0; seed < 40; seed++)
	{
		int32_t low = 0, high = 0, last = ComputeSway(seed, 0, most);
		starts.insert(last);
		for (int tic = 1; tic < 2000; tic++)
		{
			const int32_t now = ComputeSway(seed, tic, most);
			// [Doruk-Aksoy] Never a jump: under two degrees a tic.
			EXPECT_LT(std::abs(now - last), 2 * (int32_t)kDegree);
			low = std::min(low, now);
			high = std::max(high, now);
			last = now;
		}
		EXPECT_LE(high, most);
		EXPECT_GE(low, -most);
		EXPECT_GT(high, most / 2);
		EXPECT_LT(low, -most / 2);
	}
	EXPECT_GT(starts.size(), 35u);
}

TEST(FineChaseSteer, SwaysLessWithinReach)
{
	EXPECT_EQ(ComputeSwayMost(1000, 500, 400), 1000);
	EXPECT_EQ(ComputeSwayMost(1000, 200, 400), 500);
	EXPECT_EQ(ComputeSwayMost(1000, 0, 400), 0);
}

TEST(FineChaseSteer, DetoursWidenOnItsSideFirstAndMirror)
{
	EXPECT_EQ(ComputeDetour(1, 0), 25 * (int32_t)kDegree);
	EXPECT_LT(ComputeDetour(1, 0), ComputeDetour(1, 1));
	EXPECT_LT(ComputeDetour(1, 1), ComputeDetour(1, 2));
	EXPECT_LT(ComputeDetour(1, 3), 0);
	for (int k = 0; k < kDetours; k++)
		EXPECT_EQ(ComputeDetour(-1, k), -ComputeDetour(1, k));
}

TEST(FineChaseSteer, DetourEasesToNone)
{
	EXPECT_EQ(ComputeEased(40 * (int32_t)kDegree), 20 * (int32_t)kDegree);
	EXPECT_EQ(ComputeEased(-40 * (int32_t)kDegree), -20 * (int32_t)kDegree);
	EXPECT_EQ(ComputeEased(9 * (int32_t)kDegree), 0);
	EXPECT_EQ(ComputeEased(0), 0);
}
