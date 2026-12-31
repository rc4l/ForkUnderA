// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "segtime_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] An empty mark costs the span of its run of marks divided among them, so a clock
// whose tick outlasts one mark still reads it: 64 marks of 25 ns across 16 ticks of 100 ns.
TEST(SnapshotSegTime, AnEmptyMarkCostsItsRunsSpanDividedAmongItsMarks)
{
	EXPECT_EQ(25, ComputeMarkCostNs(1600, SNAP_MARK_PROBES));
	EXPECT_EQ(23, ComputeMarkCostNs(1500, SNAP_MARK_PROBES));
	EXPECT_EQ(40, ComputeMarkCostNs(40, 1));
	EXPECT_EQ(0, ComputeMarkCostNs(0, SNAP_MARK_PROBES));
}

// [Kaori-Chani] No marks, or a span below 0, cost nothing.
TEST(SnapshotSegTime, NoMarksOrANegativeSpanCostNothing)
{
	EXPECT_EQ(0, ComputeMarkCostNs(1600, 0));
	EXPECT_EQ(0, ComputeMarkCostNs(1600, -1));
	EXPECT_EQ(0, ComputeMarkCostNs(-6400, SNAP_MARK_PROBES));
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

// [Kaori-Chani] Only a tic fill's visit is told apart by rest, a packet pass visiting what changed.
TEST(SnapshotSegTime, AVisitCountsAsRestingOnlyOnATicFill)
{
	EXPECT_EQ(SNAP_VTIME_REST, ComputeVisitTime(true, false, true));
	EXPECT_EQ(SNAP_VTIME_MOVE, ComputeVisitTime(true, false, false));
	EXPECT_EQ(SNAP_VTIME_PACKET, ComputeVisitTime(true, true, true));
	EXPECT_EQ(SNAP_VTIME_PACKET, ComputeVisitTime(true, true, false));
	EXPECT_EQ(SNAP_VTIME_SKIP, ComputeVisitTime(false, false, true)) << "a far skip";
	EXPECT_EQ(SNAP_VTIME_SKIP, ComputeVisitTime(false, true, false));
}

// [Kaori-Chani] Each mirror is timed one run in 16, as often on odd tics as on even ones, whether a
// tic has one run or more, as the far skip passes a mirror over every other tic.
TEST(SnapshotSegTime, EachMirrorIsTimedOnOddAndEvenTicsAlike)
{
	const unsigned int tics = 1024;
	for (unsigned int runs = 1; runs <= 2; ++runs)
	{
		for (unsigned int id = 0; id < 2 * SNAP_SEG_SAMPLE; ++id)
		{
			unsigned int timed[2] = { 0, 0 };
			for (unsigned int tic = 0; tic < tics; ++tic)
				timed[tic & 1] += ComputeSegSampled(id, tic * runs) ? 1 : 0;
			EXPECT_EQ(tics / SNAP_SEG_SAMPLE / 2, timed[0]) << "id " << id << " runs " << runs;
			EXPECT_EQ(tics / SNAP_SEG_SAMPLE / 2, timed[1]) << "id " << id << " runs " << runs;
		}
	}
}
