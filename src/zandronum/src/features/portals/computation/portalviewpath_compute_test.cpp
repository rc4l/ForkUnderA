// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portalviewpath_compute.h"

#include <gtest/gtest.h>

using namespace zx::portaltable;

namespace {

// [Doruk-Aksoy] In at x 0 going west, out at y 512 going north, a quarter turn right and 32 up.
const PortalViewCrossing kTurn = { 0, 64, 64, 512, 32, 0xC0000000u };

}

TEST(PortalViewPath, NoCrossingIsTheStraightLine)
{
	const PortalViewSpan s = ComputePortalViewSpan(10, 0, 30, 40, {}, 0.5);
	EXPECT_EQ(s.x, 20.0);
	EXPECT_EQ(s.y, 20.0);
	EXPECT_EQ(s.oldDz, 0.0);
	EXPECT_EQ(s.newDz, 0.0);
	EXPECT_EQ(s.oldTurn, 0u);
	EXPECT_EQ(s.newTurn, 0u);
}

// [Doruk-Aksoy] Before the crossing the tic's end is brought back to the near side, after it the start is carried to the far side.
TEST(PortalViewPath, TheViewFollowsBothSides)
{
	const PortalViewSpan before = ComputePortalViewSpan(12, 64, 64, 516, { kTurn }, 0.5);
	EXPECT_EQ(before.x, 4.0);
	EXPECT_EQ(before.y, 64.0);
	EXPECT_EQ(before.oldDz, 0.0);
	EXPECT_EQ(before.newDz, -32.0);
	EXPECT_EQ(before.oldTurn, 0u);
	EXPECT_EQ(before.newTurn, 0x40000000u);

	const PortalViewSpan after = ComputePortalViewSpan(12, 64, 64, 516, { kTurn }, 0.875);
	EXPECT_EQ(after.x, 64.0);
	EXPECT_EQ(after.y, 514.0);
	EXPECT_EQ(after.oldDz, 32.0);
	EXPECT_EQ(after.newDz, 0.0);
	EXPECT_EQ(after.oldTurn, 0xC0000000u);
	EXPECT_EQ(after.newTurn, 0u);
}

TEST(PortalViewPath, TheEndsAreTheTicsOwn)
{
	const PortalViewSpan start = ComputePortalViewSpan(12, 64, 64, 516, { kTurn }, 0);
	EXPECT_EQ(start.x, 12.0);
	const PortalViewSpan end = ComputePortalViewSpan(12, 64, 64, 516, { kTurn }, 1);
	EXPECT_EQ(end.x, 64.0);
	EXPECT_EQ(end.y, 516.0);
	EXPECT_EQ(end.newDz, 0.0);
	// [Doruk-Aksoy] A view that starts and ends on the two lines has crossed.
	const PortalViewSpan still = ComputePortalViewSpan(0, 64, 64, 512, { kTurn }, 0.5);
	EXPECT_EQ(still.x, 64.0);
	EXPECT_EQ(still.y, 512.0);
}

TEST(PortalViewPath, TwoCrossingsShareTheWay)
{
	const PortalViewCrossing first = { 0, 0, 100, 0, 8, 1u }, second = { 96, 0, 200, 0, 16, 2u };
	const PortalViewSpan s = ComputePortalViewSpan(4, 0, 196, 0, { first, second }, 0.5);
	EXPECT_EQ(s.x, 98.0);
	EXPECT_EQ(s.oldDz, 8.0);
	EXPECT_EQ(s.newDz, -16.0);
	EXPECT_EQ(s.oldTurn, 1u);
	EXPECT_EQ(s.newTurn, uint32_t(0) - 2u);
}

TEST(PortalViewPath, AShownCrossingLeavesWhenTheViewAdvances)
{
	PortalViewPath path;
	path.Add(kTurn);
	path.Advance();
	EXPECT_EQ(path.Show().size(), 1u);
	EXPECT_EQ(path.Show().size(), 1u);
	path.Add(kTurn);
	path.Advance();
	EXPECT_EQ(path.Show().size(), 1u);
	path.Clear();
	EXPECT_TRUE(path.Show().empty());
}

TEST(PortalViewPath, AnUndrawnViewKeepsTheLastFew)
{
	PortalViewPath path;
	for (int i = 0; i < 20; i++)
	{
		PortalViewCrossing c = kTurn;
		c.dz = i;
		path.Add(c);
		if (i == 1) path.Show();
	}
	path.Advance();
	EXPECT_EQ(path.Show().size(), 16u);
	EXPECT_EQ(path.Show().front().dz, 4.0);
	path.Add(kTurn);
	path.Advance();
	EXPECT_EQ(path.Show().size(), 1u);
}
