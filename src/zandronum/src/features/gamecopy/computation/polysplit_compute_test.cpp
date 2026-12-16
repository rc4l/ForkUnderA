// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polysplit_compute.h"

#include <gtest/gtest.h>

using namespace zx::gamecopy;

TEST(PolySplit, ASegOffThePartitionGoesToItsSideOrIsSplit)
{
	EXPECT_EQ(ComputePolySegSide(false, false, 0, 0, 1), kPolySegFront);
	EXPECT_EQ(ComputePolySegSide(false, false, 1, 1, 0), kPolySegBack);
	EXPECT_EQ(ComputePolySegSide(false, false, 0, 1, 0), kPolySegSplit);
	EXPECT_EQ(ComputePolySegSide(false, false, 1, 0, 1), kPolySegSplit);
}

TEST(PolySplit, ASegWithOneEndOnThePartitionGoesToItsOtherEnd)
{
	EXPECT_EQ(ComputePolySegSide(true, false, 0, 1, 0), kPolySegBack);
	EXPECT_EQ(ComputePolySegSide(false, true, 0, 1, 1), kPolySegFront);
}

TEST(PolySplit, ASegOnThePartitionGoesWithTheCenter)
{
	EXPECT_EQ(ComputePolySegSide(true, true, 0, 0, 1), kPolySegBack);
	EXPECT_EQ(ComputePolySegSide(true, true, 1, 1, 0), kPolySegFront);
}

TEST(PolySplit, AFrameKeepsTheTicsSubsectorsItDidNotRebuild)
{
	EXPECT_EQ(ComputeFrameSubsectors({ 4, 7 }, {}), (std::vector<int>{ 4, 7 }));
}

TEST(PolySplit, AFrameDropsASubsectorRebuiltEmpty)
{
	EXPECT_EQ(ComputeFrameSubsectors({ 4, 7, 9 }, { { 7, false }, { 9, true } }), (std::vector<int>{ 4, 9 }));
}

TEST(PolySplit, AFrameAddsASubsectorAPolyobjectMovedIntoOnce)
{
	EXPECT_EQ(ComputeFrameSubsectors({ 4 }, { { 4, true }, { 12, true }, { 12, true }, { 13, false } }), (std::vector<int>{ 4, 12 }));
}
