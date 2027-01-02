// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portalcross_compute.h"

#include <cstdint>
#include <gtest/gtest.h>

using namespace zx::portaltable;

namespace {

const PortalLineEnds kWall = { 0, 0, 0, 128 };

}

TEST(PortalCross, ANetgameOnlyLooksThrough)
{
	EXPECT_EQ(ComputeLinePortalTypeSupported(true), kPorttVisual);
	EXPECT_EQ(ComputeLinePortalTypeSupported(false), kPorttInteractive);
}

TEST(PortalCross, PassableNeedsTheFlagAndADestination)
{
	EXPECT_TRUE(ComputeLinePortalPassable(kPortfTypeTeleport, true));
	EXPECT_FALSE(ComputeLinePortalPassable(kPortfTypeTeleport, false));
	EXPECT_FALSE(ComputeLinePortalPassable(kPortfVisible, true));
}

// [Doruk-Aksoy] A save made where the portal was capped at visual takes the type the map gives it now.
TEST(PortalCross, ALoadedPortalTakesTheMapsType)
{
	const LinePortalState saved = { kPorttVisual, kPortfVisible | kPortfPolyobj, kPortfVisible };
	const LinePortalState s = ComputeLoadedLinePortal(saved, kPorttTeleport, kPortfTypeTeleport, true);
	EXPECT_EQ(s.type, kPorttTeleport);
	EXPECT_EQ(s.defFlags, kPortfTypeTeleport);
	EXPECT_EQ(s.flags, kPortfTypeTeleport | kPortfPolyobj);
	EXPECT_EQ(ComputeLoadedLinePortal(saved, kPorttTeleport, kPortfTypeTeleport, false).flags, 0);
}

TEST(PortalCross, AVelocityTurnsWithItsPortal)
{
	const PortalLineEnds north = { 0, 512, 128, 512 };
	const PortalMove quarter = ComputePortalMove(kWall, north, false, 0);
	const PortalVec v = ComputePortalTurned(quarter, -8, 3);
	EXPECT_EQ(v.x, -3.0);
	EXPECT_EQ(v.y, -8.0);
	const PortalLineEnds facing = { 512, 128, 512, 0 };
	const PortalVec same = ComputePortalTurned(ComputePortalMove(kWall, facing, false, 0), -8, 3);
	EXPECT_EQ(same.x, -8.0);
	EXPECT_EQ(same.y, 3.0);
}

TEST(PortalCross, OnlyTheFrontLeadsIn)
{
	EXPECT_TRUE(ComputeEntersPortal(0, 1));
	EXPECT_FALSE(ComputeEntersPortal(1, 0));
	EXPECT_FALSE(ComputeEntersPortal(0, 0));
	EXPECT_FALSE(ComputeEntersPortal(1, 1));
}

TEST(PortalCross, TheFractionIsWhereTheMoveMeetsTheLine)
{
	EXPECT_EQ(ComputeCrossingFraction(kWall, 4, 64, -12, 64), 0.25);
	EXPECT_EQ(ComputeCrossingFraction(kWall, 4, 0, -4, 100), 0.5);
	EXPECT_EQ(ComputeCrossingFraction(kWall, 4, 64, 2, 64), 1.0);
	EXPECT_EQ(ComputeCrossingFraction(kWall, 4, 64, 8, 64), 0.0);
	EXPECT_EQ(ComputeCrossingFraction(kWall, 4, 64, 4, 90), 0.0);
}

// [Doruk-Aksoy] A line going north has its front to the east.
TEST(PortalCross, AStepOffALineGoesToItsFront)
{
	const PortalVec east = ComputeStepOffLine(kWall, 0.5);
	EXPECT_EQ(east.x, 0.5);
	EXPECT_EQ(east.y, 0.0);
	const PortalLineEnds point = { 7, 9, 7, 9 };
	EXPECT_EQ(ComputeStepOffLine(point, 0.5).x, 0.0);
	EXPECT_EQ(ComputeStepOffLine(point, 0.5).y, 0.0);
}

TEST(PortalCross, FarUnitsKeepTheirRawValue)
{
	EXPECT_EQ(ComputeUnitsToRaw(1.5), 98304);
	EXPECT_EQ(ComputeUnitsToRaw(-1.5), -98304);
	EXPECT_EQ(ComputeUnitsToRaw(40000), int64_t(40000) * 65536);
}

TEST(PortalCross, TheNearestPointStaysOnTheLine)
{
	const PortalVec mid = ComputeClosestOnLine(kWall, 16, 40);
	EXPECT_EQ(mid.x, 0.0);
	EXPECT_EQ(mid.y, 40.0);
	EXPECT_EQ(ComputeClosestOnLine(kWall, 16, -5).y, 0.0);
	EXPECT_EQ(ComputeClosestOnLine(kWall, 16, 500).y, 128.0);
	const PortalLineEnds point = { 7, 9, 7, 9 };
	EXPECT_EQ(ComputeClosestOnLine(point, 16, 500).x, 7.0);
	EXPECT_EQ(ComputeClosestOnLine(point, 16, 500).y, 9.0);
}
