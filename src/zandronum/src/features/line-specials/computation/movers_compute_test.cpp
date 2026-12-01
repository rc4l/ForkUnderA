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

// [Doruk-Aksoy] uzdoom@4f02fc2837: a Doom crusher keeps crushing through what blocks it, and keeps a last step that lands exactly on its destination.
TEST(LineSpecialsMovers, ADoomCrusherKeepsItsMoveUnlessALastStepFallsShort)
{
	EXPECT_FALSE(ComputeCrushStopsMove(10, false, false, false));
	EXPECT_FALSE(ComputeCrushStopsMove(10, false, true, true));
	EXPECT_TRUE(ComputeCrushStopsMove(10, false, true, false));
	EXPECT_TRUE(ComputeCrushStopsMove(-1, false, false, false));   // [Doruk-Aksoy] a mover that does not crush
	EXPECT_TRUE(ComputeCrushStopsMove(-1, false, true, true));
	EXPECT_TRUE(ComputeCrushStopsMove(10, true, false, false));    // [Doruk-Aksoy] Hexen's way stops every time
	EXPECT_TRUE(ComputeCrushStopsMove(10, true, true, true));
	EXPECT_FALSE(ComputeCrushStopsMove(0, false, false, false));   // [Doruk-Aksoy] crush 0 still crushes, without damage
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
