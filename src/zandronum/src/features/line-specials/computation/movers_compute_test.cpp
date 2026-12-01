// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/line-specials/computation/movers_compute.h"

#include <gtest/gtest.h>

using namespace zx::linespecials;

TEST(LineSpecialsMovers, CrushModeArgumentPicksUZDoomsModeElseTheGamesOwn)
{
	EXPECT_EQ(kCrushDoom, ComputeCrushMode(1, true, true));
	EXPECT_EQ(kCrushHexen, ComputeCrushMode(2, false, true));
	EXPECT_EQ(kCrushSlowdown, ComputeCrushMode(3, true, false));
	EXPECT_EQ(kCrushHexen, ComputeCrushMode(0, true, true));
	EXPECT_EQ(kCrushSlowdown, ComputeCrushMode(0, false, true));
	EXPECT_EQ(kCrushDoom, ComputeCrushMode(4, false, false));
	EXPECT_EQ(kCrushDoom, ComputeCrushMode(-1, false, false));
}

// [Doruk-Aksoy] Slowdown mode always slows; Doom and Hexen keep Zandronum's one-unit rule.
TEST(LineSpecialsMovers, CrushersSlowInSlowdownModeOrAtOneUnitBothWays)
{
	EXPECT_TRUE(ComputeCrushSlowdown(kCrushSlowdown, false));
	EXPECT_TRUE(ComputeCrushSlowdown(kCrushDoom, true));
	EXPECT_TRUE(ComputeCrushSlowdown(kCrushHexen, true));
	EXPECT_FALSE(ComputeCrushSlowdown(kCrushDoom, false));
	EXPECT_FALSE(ComputeCrushSlowdown(kCrushHexen, false));
}

TEST(LineSpecialsMovers, GenericCrushersSlowWhenBothSpeedsAreTwentyFourOrUnder)
{
	EXPECT_TRUE(ComputeCrusherSpeedsSlow(24, 24));
	EXPECT_TRUE(ComputeCrusherSpeedsSlow(8, 16));
	EXPECT_FALSE(ComputeCrusherSpeedsSlow(25, 8));
	EXPECT_FALSE(ComputeCrusherSpeedsSlow(8, 25));
}

TEST(LineSpecialsMovers, StairsCrushOnACrushFlagsFirstStepTheHexenWay)
{
	const StairCrush first = ComputeStairCrush(kStairCrush, true, false);
	EXPECT_EQ(10, first.crush);
	EXPECT_TRUE(first.hexen);
	EXPECT_EQ(-1, ComputeStairCrush(kStairCrush, false, false).crush);
}

// [Doruk-Aksoy] Doom's turbo stairs crush every step without specials, sync or not, as Zandronum and UZDoom's later steps do.
TEST(LineSpecialsMovers, TurboStairsCrushTheDoomWayUnlessFoundBySpecials)
{
	const StairCrush turbo = ComputeStairCrush(0, true, true);
	EXPECT_EQ(10, turbo.crush);
	EXPECT_FALSE(turbo.hexen);
	EXPECT_EQ(10, ComputeStairCrush(kStairSync, false, true).crush);
	EXPECT_EQ(10, ComputeStairCrush(kStairCrush, false, true).crush);
	EXPECT_EQ(-1, ComputeStairCrush(kStairUseSpecials, true, true).crush);
	EXPECT_EQ(-1, ComputeStairCrush(kStairUseSpecials | kStairSync, false, true).crush);
	EXPECT_EQ(-1, ComputeStairCrush(0, false, false).crush);
}
