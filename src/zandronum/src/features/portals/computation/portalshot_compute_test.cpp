// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portalshot_compute.h"

#include <cstdint>
#include <gtest/gtest.h>
#include <vector>

using namespace zx::portaltable;

namespace {

// [Doruk-Aksoy] Its front faces east, as P_PointOnLineSide has it: to the right of the way up it.
const PortalLineEnds kWall = { 0, 0, 0, 128 };

}

TEST(PortalShot, OpensBetweenTheFloorsAndCeilings)
{
	EXPECT_TRUE(ComputeShotOpensPortal(41, 0, 128, false, 0, 0));
	EXPECT_TRUE(ComputeShotOpensPortal(41, 0, 128, true, 0, 128));
	EXPECT_TRUE(ComputeShotOpensPortal(41, 0, 128, true, 41, 128));
	EXPECT_TRUE(ComputeShotOpensPortal(41, 0, 128, true, 0, 41));
}

TEST(PortalShot, TheFloorOrCeilingInFrontStopsItFirst)
{
	EXPECT_FALSE(ComputeShotOpensPortal(0, 0, 128, false, 0, 0));
	EXPECT_FALSE(ComputeShotOpensPortal(128, 0, 128, false, 0, 0));
}

TEST(PortalShot, TheWallOverOrUnderTheOpeningStopsIt)
{
	EXPECT_FALSE(ComputeShotOpensPortal(41, 0, 128, true, 48, 128));
	EXPECT_FALSE(ComputeShotOpensPortal(41, 0, 128, true, 0, 32));
}

TEST(PortalShot, ATraceGoesThroughEachPlaneOnceOnItsWay)
{
	EXPECT_TRUE(ComputeTracePastPlane(true, -1, 0, INT64_MAX));
	EXPECT_FALSE(ComputeTracePastPlane(true, 0, 0, INT64_MAX));
	EXPECT_FALSE(ComputeTracePastPlane(true, -1, 0, 0));
	EXPECT_FALSE(ComputeTracePastPlane(true, -1, 0, -64));
	EXPECT_TRUE(ComputeTracePastPlane(false, 129, 128, INT64_MIN));
	EXPECT_FALSE(ComputeTracePastPlane(false, 128, 128, INT64_MIN));
	EXPECT_FALSE(ComputeTracePastPlane(false, 129, 128, 128));
	EXPECT_FALSE(ComputeTracePastPlane(false, 129, 128, 192));
}

TEST(PortalShot, AnOffsetGoesInByTheFrontOnly)
{
	EXPECT_DOUBLE_EQ(ComputeOffsetEnters(kWall, 24, 64, -8, 64), 0.75);
	EXPECT_EQ(ComputeOffsetEnters(kWall, -24, 64, 8, 64), -1);
	EXPECT_EQ(ComputeOffsetEnters(kWall, 24, 64, 8, 64), -1);
	EXPECT_EQ(ComputeOffsetEnters(kWall, 24, 64, 0, 64), -1);
	EXPECT_DOUBLE_EQ(ComputeOffsetEnters(kWall, 0, 64, -8, 64), 0);
}

TEST(PortalShot, AnOffsetPastTheEndsOfTheLineMissesIt)
{
	EXPECT_EQ(ComputeOffsetEnters(kWall, 24, 160, -8, 160), -1);
	EXPECT_EQ(ComputeOffsetEnters(kWall, 24, -32, -8, -32), -1);
}

TEST(PortalShot, ARailRunsOnFromStretchToStretch)
{
	const std::vector<double> lengths = { 10, 2, 20 };
	RailAlong at = { 0, lengths[0] };
	EXPECT_FALSE(ComputeRailAdvance(lengths, 6, at));
	EXPECT_EQ(at.stretch, 0u);
	EXPECT_TRUE(ComputeRailAdvance(lengths, 7, at));
	EXPECT_EQ(at.stretch, 2u);
	EXPECT_DOUBLE_EQ(at.left, 19);
}

TEST(PortalShot, ARailStaysOnItsLastStretch)
{
	const std::vector<double> lengths = { 10 };
	RailAlong at = { 0, lengths[0] };
	EXPECT_FALSE(ComputeRailAdvance(lengths, 30, at));
	EXPECT_EQ(at.stretch, 0u);
	EXPECT_DOUBLE_EQ(at.left, -20);
}

TEST(PortalShot, TheNearestPointOfAStretchIsOnIt)
{
	const PortalVec beside = ComputeRailNearest(0, 0, 100, 0, 100 * 100, 30, 50);
	EXPECT_DOUBLE_EQ(beside.x, 30);
	EXPECT_DOUBLE_EQ(beside.y, 0);
	EXPECT_DOUBLE_EQ(ComputeRailNearest(0, 0, 100, 0, 100 * 100, -30, 50).x, 0);
	EXPECT_DOUBLE_EQ(ComputeRailNearest(0, 0, 100, 0, 100 * 100, 300, 50).x, 100);
}
