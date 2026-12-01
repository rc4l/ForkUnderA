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

TEST(LineSpecialsMovers, AStopHoldsOrRemovesByItsArgumentAndElseByTheGame)
{
	EXPECT_FALSE(ComputeStopRemoves(1, true));
	EXPECT_TRUE(ComputeStopRemoves(2, false));
	EXPECT_FALSE(ComputeStopRemoves(0, false));
	EXPECT_TRUE(ComputeStopRemoves(0, true));    // [Doruk-Aksoy] Hexen's stops remove, so a later trigger starts a new mover
	EXPECT_FALSE(ComputeStopRemoves(7, false));
}

// [Doruk-Aksoy] An animated door's middle takes its top's look where it has none of its own.
TEST(LineSpecialsMovers, ADoorsMiddleInheritsItsTopsPictureOffsetsAndScaleWhereUnset)
{
	const long long u = 65536;
	const PartLook top = { 7, 16 * u, -8 * u, 2 * u, u / 2 };
	const PartLook empty = { 0, 0, 0, u, u };
	const PartLook got = ComputeInheritPart(empty, top);
	EXPECT_EQ(7, got.texture);
	EXPECT_EQ(16 * u, got.xoffset);
	EXPECT_EQ(-8 * u, got.yoffset);
	EXPECT_EQ(2 * u, got.xscale);
	EXPECT_EQ(u / 2, got.yscale);
	const PartLook own = { 3, 4 * u, 5 * u, 3 * u, 3 * u };
	const PartLook kept = ComputeInheritPart(own, top);
	EXPECT_EQ(3, kept.texture);
	EXPECT_EQ(4 * u, kept.xoffset);
	EXPECT_EQ(5 * u, kept.yoffset);
	EXPECT_EQ(3 * u, kept.xscale);
	EXPECT_EQ(3 * u, kept.yscale);
	const PartLook unscaled = { 7, 0, 0, 0, 0 };
	EXPECT_EQ(u, ComputeInheritPart(empty, unscaled).xscale);   // [Doruk-Aksoy] a scale of 0 is not taken
}

TEST(LineSpecialsMovers, ASectorLinksToItsOwnOppositePlaneOnly)
{
	EXPECT_TRUE(ComputeSelfLinkAllowed(false, false, true));    // [Doruk-Aksoy] its floor moves its own ceiling
	EXPECT_TRUE(ComputeSelfLinkAllowed(true, true, false));     // [Doruk-Aksoy] its ceiling moves its own floor
	EXPECT_FALSE(ComputeSelfLinkAllowed(false, true, false));
	EXPECT_FALSE(ComputeSelfLinkAllowed(true, false, true));
	EXPECT_FALSE(ComputeSelfLinkAllowed(false, true, true));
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
