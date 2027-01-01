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
	EXPECT_EQ(ComputeStride(Deg(45), kBankStride), 256);
	EXPECT_EQ(ComputeStride(Deg(110), kBankStride), kBankStride);
	EXPECT_EQ(ComputeStride(Deg(170), kBankStride), kBankStride);
	EXPECT_EQ(ComputeStrideNear(Deg(170), Deg(10), 100000, 100, kBankStride), kBankStride);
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

TEST(FineChaseSteer, OneStuckForLongStillLooksRoundWhateverItsBeat)
{
	for (int stuck = 0; stuck <= 2; stuck++)
		for (int roll = 0; roll < 4; roll++)
			EXPECT_TRUE(ComputeLooksRound(stuck, roll));
	int looks = 0;
	for (int roll = 0; roll < 256; roll++)
		looks += ComputeLooksRound(255, roll);
	EXPECT_EQ(looks, 64);
}

TEST(FineChaseSteer, AmongOthersItSeldomStepsBack)
{
	EXPECT_TRUE(ComputeTries(ComputeDetour(1, 7), false, 1));
	EXPECT_TRUE(ComputeTries(ComputeDetour(1, 7), true, 8));
	EXPECT_FALSE(ComputeTries(ComputeDetour(1, 7), true, 1));
	EXPECT_FALSE(ComputeTries(ComputeDetour(-1, 7), true, 1));
	EXPECT_TRUE(ComputeTries(ComputeDetour(-1, 2), true, 1));
}

TEST(FineChaseSteer, KeepsItsSideUntilItWalkedFreely)
{
	EXPECT_TRUE(ComputePicksSide(0, 0));
	EXPECT_FALSE(ComputePicksSide(-1, 7));
	EXPECT_TRUE(ComputePicksSide(-1, 8));
}

TEST(FineChaseSteer, AJamAmongOthersIsSettledOnceItLasts)
{
	EXPECT_EQ(ComputeJamCalls(2, true, 5), 0);
	EXPECT_EQ(ComputeJamCalls(255, false, 5), 0);
	EXPECT_EQ(ComputeJamCalls(3, true, 0), 16);
	EXPECT_EQ(ComputeJamCalls(3, true, 255), 31);
}

TEST(FineChaseSteer, SlidesAlongTheLongerAxisFirstAndNeverPastItsPoint)
{
	const Slides both = ComputeSlides(-43 * 16, -20 * 16, 8 * 16);
	ASSERT_EQ(both.count, 2);
	EXPECT_EQ(both.x[0], -8 * 16);
	EXPECT_EQ(both.y[0], 0);
	EXPECT_EQ(both.x[1], 0);
	EXPECT_EQ(both.y[1], -8 * 16);
	const Slides last = ComputeSlides(15, 4 * 16, 8 * 16);
	ASSERT_EQ(last.count, 1);
	EXPECT_EQ(last.x[0], 0);
	EXPECT_EQ(last.y[0], 4 * 16);
	EXPECT_EQ(ComputeSlides(3, -3, 128).count, 0);
}
