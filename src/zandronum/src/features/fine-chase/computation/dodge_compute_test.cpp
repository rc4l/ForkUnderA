// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/dodge_compute.h"

#include <gtest/gtest.h>

using namespace zx::finechase;

TEST(FineChaseDodge, AShotAtItIsAThreat)
{
	const Threat threat = ComputeThreat(8000, 0, 400, 0, 600, 100);
	EXPECT_EQ(threat.tics, 20);
	EXPECT_EQ(threat.need, 600);
	EXPECT_EQ(threat.side, 1);
}

TEST(FineChaseDodge, TheNearerWayOutIsItsOwnSide)
{
	EXPECT_EQ(ComputeThreat(8000, 200, 400, 0, 600, 100).side, 1);
	EXPECT_EQ(ComputeThreat(8000, 200, 400, 0, 600, 100).need, 400);
	EXPECT_EQ(ComputeThreat(8000, -200, 400, 0, 600, 100).side, -1);
	EXPECT_EQ(ComputeThreat(-8000, -200, -400, 0, 600, 100).side, 1);
	EXPECT_EQ(ComputeThreat(100, 0, 400, 0, 600, 100).tics, 0 + 1);
}

TEST(FineChaseDodge, NoneThatMissesOrFliesAwayOrStandsOrIsFar)
{
	EXPECT_EQ(ComputeThreat(8000, 600, 400, 0, 600, 100).tics, 0);
	EXPECT_EQ(ComputeThreat(-8000, 0, 400, 0, 600, 100).tics, 0);
	EXPECT_EQ(ComputeThreat(8000, 0, 0, 0, 600, 100).tics, 0);
	EXPECT_EQ(ComputeThreat(80000, 0, 400, 0, 600, 100).tics, 0);
}

TEST(FineChaseDodge, StepsAsideLateButInTime)
{
	const DodgeTimes far = ComputeDodgeTimes(1000, Threat{ 60, 1, 600 }, 50);
	EXPECT_EQ(far.from, 1000 + 60 - 12 - 6);
	EXPECT_EQ(far.until, far.from + 18);
	// [Doruk-Aksoy] Too late for all of it, as soon as it can.
	EXPECT_EQ(ComputeDodgeTimes(1000, Threat{ 8, 1, 600 }, 50).from, 1004);
	EXPECT_EQ(ComputeDodgeTimes(1000, Threat{ 8, 1, 6000 }, 0).until, 1004 + 35 + 6);
}
