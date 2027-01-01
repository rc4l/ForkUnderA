// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/stance_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <set>

#include "features/fine-chase/computation/steer_compute.h"

using namespace zx::finechase;

namespace {

const uint32_t kHalf = 0x80000000u;

} // namespace

TEST(FineChaseStance, ATurnGrowsWithTheTicsAndNoRateIsNoLimit)
{
	EXPECT_EQ(ComputeTurnMost(12 * kDegree, 4), 48 * kDegree);
	EXPECT_EQ(ComputeTurnMost(12 * kDegree, 0), 12 * kDegree);
	EXPECT_EQ(ComputeTurnMost(45 * kDegree, 200), kHalf);
	EXPECT_EQ(ComputeTurnMost(0, 4), kHalf);
}

TEST(FineChaseStance, AimsAsLongAsAStillTargetTakesAndTwoMore)
{
	EXPECT_EQ(ComputeAimCalls(100 * kDegree, 40 * kDegree), 4);
	EXPECT_EQ(ComputeAimCalls(10 * kDegree, 40 * kDegree), 2);
	EXPECT_EQ(ComputeAimCalls(kHalf, 1), 255);
	EXPECT_EQ(ComputeAimCalls(kHalf, 0), 255);
}

TEST(FineChaseStance, BacksFromATargetTooNearAndOnForItsTime)
{
	EXPECT_FALSE(ComputeBacks(true, false, 10, 0));
	EXPECT_TRUE(ComputeBacks(false, true, 99, 100));
	EXPECT_FALSE(ComputeBacks(false, false, 100, 100));
	EXPECT_TRUE(ComputeBacks(true, false, 120, 100));
	EXPECT_FALSE(ComputeBacks(true, true, 120, 100));
	EXPECT_FALSE(ComputeBacks(true, false, 150, 100));
}

TEST(FineChaseStance, LegsMostlyChangeSideAndLastAWhile)
{
	int same = 0, other = 0, straight = 0;
	for (int roll = 0; roll < 256; roll++)
	{
		const Leg first = ComputeLeg(roll, 0);
		EXPECT_EQ(std::abs(first.side), 1);
		const Leg next = ComputeLeg(roll, 1), mirrored = ComputeLeg(roll, -1);
		EXPECT_EQ(next.side, -mirrored.side);
		same += next.side == 1;
		other += next.side == -1;
		straight += next.side == 0;
		EXPECT_GE(next.tics, 12);
		EXPECT_LE(next.tics, 89);
	}
	EXPECT_EQ(same, 64);
	EXPECT_EQ(other, 128);
	EXPECT_EQ(straight, 64);
}

TEST(FineChaseStance, StrafesWideWhereItKeepsItsDistanceAndNarrowFarOff)
{
	EXPECT_EQ(ComputeStrafe(1, 200, 300, 1000), 90 * (int32_t)kDegree);
	EXPECT_EQ(ComputeStrafe(-1, 300, 300, 1000), -90 * (int32_t)kDegree);
	EXPECT_EQ(ComputeStrafe(1, 5000, 300, 1000), 35 * (int32_t)kDegree);
	EXPECT_EQ(ComputeStrafe(1, 0, 0, 1000), 55 * (int32_t)kDegree);
	EXPECT_EQ(ComputeStrafe(1, 500, 0, 1000), 45 * (int32_t)kDegree);
	EXPECT_EQ(ComputeStrafe(0, 500, 0, 1000), 0);
}

TEST(FineChaseStance, BackingNeverLeadsTowardsTheTarget)
{
	std::set<int32_t> all;
	for (int k = 0; k < kBackTries; k++)
	{
		EXPECT_GT(ComputeApart((uint32_t)ComputeBackTry(1, k), 0), 90 * kDegree);
		EXPECT_EQ((uint32_t)ComputeBackTry(-1, k), 0u - (uint32_t)ComputeBackTry(1, k));
		all.insert(ComputeBackTry(1, k));
	}
	EXPECT_EQ(all.size(), (size_t)kBackTries);
	EXPECT_EQ((uint32_t)ComputeBackTry(0, 0), kHalf);
	EXPECT_EQ(ComputeBackTry(0, 2), ComputeBackTry(1, 2));
}

TEST(FineChaseStance, ATimeFromAnotherLevelsClockIsOver)
{
	EXPECT_FALSE(ComputeTimeOver(110, 100, 90));
	EXPECT_TRUE(ComputeTimeOver(100, 100, 90));
	EXPECT_TRUE(ComputeTimeOver(5000, 100, 90));
}
