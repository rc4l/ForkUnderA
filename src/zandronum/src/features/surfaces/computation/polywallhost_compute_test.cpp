// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/surfaces/computation/polywallhost_compute.h"

using namespace zx::surfaces;

// [Doruk-Aksoy] ZDCMP2's sliding door (polyobject 1): a wall facing north (+y) runs west, so its body lies to the south.
TEST(PolyWallProbe, SitsBehindTheWallInsideTheBody)
{
	float px, py;
	ComputePolyWallProbe(-5632.f, 648.f, -5760.f, 648.f, px, py);
	EXPECT_FLOAT_EQ(-5696.f, px);
	EXPECT_FLOAT_EQ(648.f - kPolyWallProbeInset, py);
}

TEST(PolyWallProbe, FollowsTheSideOrder)
{
	float px, py;
	ComputePolyWallProbe(0.f, 0.f, 0.f, 64.f, px, py);
	EXPECT_FLOAT_EQ(-kPolyWallProbeInset, px);
	EXPECT_FLOAT_EQ(32.f, py);
	ComputePolyWallProbe(0.f, 64.f, 0.f, 0.f, px, py);
	EXPECT_FLOAT_EQ(kPolyWallProbeInset, px);
	EXPECT_FLOAT_EQ(32.f, py);
}

TEST(PolyWallProbe, DiagonalWallMovesOneUnit)
{
	float px, py;
	ComputePolyWallProbe(0.f, 0.f, 30.f, 40.f, px, py);
	EXPECT_FLOAT_EQ(15.f - 0.8f, px);
	EXPECT_FLOAT_EQ(20.f + 0.6f, py);
}

TEST(PolyWallProbe, WallOfNoLengthGivesItsMiddle)
{
	float px, py;
	ComputePolyWallProbe(8.f, 8.f, 8.f, 8.f, px, py);
	EXPECT_FLOAT_EQ(8.f, px);
	EXPECT_FLOAT_EQ(8.f, py);
}

// [Doruk-Aksoy] ZDCMP2's dig site gate (polyobjects 117 and 118), whose texture jumped 144 units up as it slid over the gatehouse.
TEST(PolyWallPegging, OnlyATwoSidedPolyobjectLineKeepsItsOwnSectors)
{
	EXPECT_TRUE(ComputePegsToOwnSectors(true, true));
	EXPECT_FALSE(ComputePegsToOwnSectors(true, false));
	EXPECT_FALSE(ComputePegsToOwnSectors(false, true));
	EXPECT_FALSE(ComputePegsToOwnSectors(false, false));
}
