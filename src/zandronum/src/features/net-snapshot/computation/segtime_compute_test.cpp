// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "segtime_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] An empty mark costs its probes' middle in any order, one slow probe not moving it.
TEST(SnapshotSegTime, AnEmptyMarkCostsItsProbesMiddleInAnyOrder)
{
	const long long probes[] = { 40, 25, 900, 30, 35 };
	EXPECT_EQ(35, ComputeMarkCostNs(probes, 5));
	EXPECT_EQ(40, ComputeMarkCostNs(probes, 4));
	EXPECT_EQ(40, ComputeMarkCostNs(probes, 1));
}

// [Kaori-Chani] No probes, or a middle below 0, cost nothing.
TEST(SnapshotSegTime, NoProbesOrANegativeMiddleCostNothing)
{
	const long long probes[] = { -5, -3, -4 };
	EXPECT_EQ(0, ComputeMarkCostNs(probes, 0));
	EXPECT_EQ(0, ComputeMarkCostNs(probes, -1));
	EXPECT_EQ(0, ComputeMarkCostNs(probes, 3));
}

// [Kaori-Chani] Past SNAP_MARK_PROBES_MAX the rest aren't read, which here would move the middle.
TEST(SnapshotSegTime, OnlyTheFirstProbesUpToTheMostAreRead)
{
	long long probes[SNAP_MARK_PROBES_MAX + 4];
	for (int k = 0; k < SNAP_MARK_PROBES_MAX + 4; ++k)
		probes[k] = (k < 9) ? 1 : 100;
	EXPECT_EQ(1, ComputeMarkCostNs(probes, SNAP_MARK_PROBES_MAX + 4));
	EXPECT_EQ(1, ComputeMarkCostNs(probes, SNAP_MARK_PROBES_MAX));
	EXPECT_EQ(100, ComputeMarkCostNs(probes + 4, SNAP_MARK_PROBES_MAX));
}

// [Kaori-Chani] A part loses its marks' cost once each, never going below 0.
TEST(SnapshotSegTime, APartLosesEachMarksCostButNeverGoesBelowNothing)
{
	EXPECT_EQ(800, ComputeSegNs(1000, 4, 50));
	EXPECT_EQ(0, ComputeSegNs(200, 4, 50));
	EXPECT_EQ(0, ComputeSegNs(100, 4, 50));
	EXPECT_EQ(500, ComputeSegNs(500, 0, 50));
	EXPECT_EQ(500, ComputeSegNs(500, 7, 0));
}
