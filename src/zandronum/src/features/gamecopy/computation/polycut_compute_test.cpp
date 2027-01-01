// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polycut_compute.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace zx::gamecopy;

namespace {

// [Doruk-Aksoy] The node builder's own distances, in raw fixed units.
const double kMerge = 6, kReach = 7;

} // namespace

TEST(PolyCut, AWallCutWellInsideIsCut)
{
	EXPECT_EQ(ComputeUncutSide(0, 0, 1000, 0, 0.5, 1, kReach), -1);
	EXPECT_EQ(ComputeUncutSide(0, 0, 1000, 0, 0.007, 1, kReach), -1);
	EXPECT_EQ(ComputeUncutSide(0, 0, 0, 1000, 0.993, -1, kReach), -1);
}

TEST(PolyCut, ACutAtTheStartLeavesTheWallOnTheEndsSide)
{
	EXPECT_EQ(ComputeUncutSide(0, 0, 1000, 0, 0.0069, 1, kReach), 0);
	EXPECT_EQ(ComputeUncutSide(0, 0, 0, 1000, 0.0069, -1, kReach), 1);
}

TEST(PolyCut, ACutAtTheEndLeavesTheWallOnTheStartsSide)
{
	EXPECT_EQ(ComputeUncutSide(0, 0, 1000, 0, 0.9931, 1, kReach), 1);
	EXPECT_EQ(ComputeUncutSide(0, 0, 0, 1000, 0.9931, -1, kReach), 0);
}

// [Doruk-Aksoy] The crash: a sliver is cut far from either end as a share of its length, yet both cuts lie where the builder merges them into an end, so it was cut again forever.
TEST(PolyCut, AShortSliverIsNeverCutIntoItself)
{
	for (int length = 1; length < 400; length++)
		for (int cut = 1; cut < 200; cut++)
			for (double angle = 0; angle < 6.3; angle += 0.37)
			{
				const double frac = cut / 200.0, x2 = length * std::cos(angle), y2 = length * std::sin(angle);
				if (ComputeUncutSide(0, 0, x2, y2, frac, 1, kReach) >= 0) continue;
				const double px = std::trunc(frac * x2), py = std::trunc(frac * y2);
				EXPECT_FALSE(std::fabs(px) < kMerge && std::fabs(py) < kMerge) << length << " cut at " << frac;
				EXPECT_FALSE(std::fabs(std::trunc(x2) - px) < kMerge - 1 && std::fabs(std::trunc(y2) - py) < kMerge - 1) << length << " cut at " << frac;
			}
}

TEST(PolyCut, APathHasRoomForEveryWallTwice)
{
	EXPECT_TRUE(ComputeMaySplit(0, 1));
	EXPECT_TRUE(ComputeMaySplit(39, 4));
	EXPECT_FALSE(ComputeMaySplit(40, 4));
}

TEST(PolyCut, NoPathIsDeeperThanAWorkersStackHolds)
{
	EXPECT_TRUE(ComputeMaySplit(2047, 100000));
	EXPECT_FALSE(ComputeMaySplit(2048, 100000));
}
