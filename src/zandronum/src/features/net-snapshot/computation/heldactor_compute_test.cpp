// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/net-snapshot/computation/heldactor_compute.h"

using namespace zx::netsnapshot;

TEST(HeldActor, AHeldMirrorStandsOnTheRecordsTics)
{
	EXPECT_EQ(ComputeMirrorHoldTics(5, 8), 5);
	EXPECT_EQ(ComputeMirrorHoldTics(0, 8), 1);
	EXPECT_EQ(ComputeMirrorHoldTics(255, -1), -1);
}

TEST(HeldActor, AClientOwesTheStateUntilToldSinceTheEdge)
{
	EXPECT_FALSE(ComputeHoldOwesState(0, 0));
	EXPECT_FALSE(ComputeHoldOwesState(0, 9));
	EXPECT_TRUE(ComputeHoldOwesState(9, 0));
	EXPECT_TRUE(ComputeHoldOwesState(9, 8));
	EXPECT_FALSE(ComputeHoldOwesState(9, 9));
	EXPECT_FALSE(ComputeHoldOwesState(9, 10));
	EXPECT_TRUE(ComputeHoldOwesState(3, 65530));
	EXPECT_FALSE(ComputeHoldOwesState(65530, 3));
}

TEST(HeldActor, AnEdgeIsItsFramesLowWordAndNeverNone)
{
	EXPECT_EQ(ComputeHoldEdge(7), 7);
	EXPECT_EQ(ComputeHoldEdge(0x10007), 7);
	EXPECT_EQ(ComputeHoldEdge(0x20000), 1);
}

TEST(HeldActor, AStatesAgeLeavesOutItsHeldTics)
{
	EXPECT_EQ(ComputeUnheldAge(73, 70, false), 3);
	EXPECT_EQ(ComputeUnheldAge(73, 70, true), 0);
	EXPECT_EQ(ComputeUnheldAge(4, 0, false), 4);
	EXPECT_EQ(ComputeUnheldAge(4, 5, false), 0);
}

TEST(HeldActor, AReleasedMirrorRunsUntilItLeavesTheRecordsStateWithTheServer)
{
	EXPECT_EQ(ComputeReleasedRun(105, 104), 1);
	EXPECT_EQ(ComputeReleasedRun(105, 98), 7);
	EXPECT_EQ(ComputeReleasedRun(105, 105), 0);
	EXPECT_EQ(ComputeReleasedRun(104, 105), -1);
	EXPECT_EQ(ComputeReleasedRun(-1, 105), -1);
	EXPECT_EQ(ComputeReleasedRun(105, -1), -1);
}
