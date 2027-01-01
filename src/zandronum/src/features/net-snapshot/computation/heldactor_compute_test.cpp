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

TEST(HeldActor, AnEdgeCountsAnActorsHoldsBegunAndEnded)
{
	EXPECT_EQ(ComputeHoldEdge(4, true, false, true), 5);
	EXPECT_EQ(ComputeHoldEdge(4, true, true, false), 5);
	EXPECT_EQ(ComputeHoldEdge(4, true, true, true), 4);
	EXPECT_EQ(ComputeHoldEdge(4, true, false, false), 4);
	EXPECT_EQ(ComputeHoldEdge(4, false, false, true), 4);
	EXPECT_EQ(ComputeHoldEdge(65535, true, false, true), 0);
}

// [Doruk-Aksoy] Captures at 35 a second for an hour, past the 16 bits a frame number once wrapped at.
TEST(HeldActor, AStateIsOwedOnceAnEdgeHoweverLongAfterOrBefore)
{
	unsigned short edge = 0, told = 0;
	int sends = 0;
	bool was = false;
	for (int capture = 0; capture < 126000; ++capture)
	{
		const bool held = capture >= 40000 && capture < 40070;
		edge = ComputeHoldEdge(edge, true, was, held);
		was = held;
		if (ComputeHoldOwesState(edge, told))
		{
			++sends;
			told = edge;
			EXPECT_TRUE(capture == 40000 || capture == 40070) << capture;
		}
	}
	EXPECT_EQ(sends, 2);
}

// [Doruk-Aksoy] The record that tells a release is lost, so the count goes back to the one acknowledged and the state goes out again.
TEST(HeldActor, AnEdgeWhoseRecordIsLostIsOwedAgain)
{
	const unsigned short acked = ComputeHoldEdge(6, true, false, true), released = ComputeHoldEdge(acked, true, true, false);
	unsigned short told = acked;
	EXPECT_TRUE(ComputeHoldOwesState(released, told));
	told = released;
	EXPECT_FALSE(ComputeHoldOwesState(released, told));
	told = acked;
	EXPECT_TRUE(ComputeHoldOwesState(released, told));
}

TEST(HeldActor, AMirrorToldDeadSinceItsFlagsIsNotHeld)
{
	EXPECT_TRUE(ComputeMirrorHeld(true, false, 0, 100));
	EXPECT_FALSE(ComputeMirrorHeld(true, true, 110, 100));
	EXPECT_TRUE(ComputeMirrorHeld(true, true, 90, 100));
	EXPECT_FALSE(ComputeMirrorHeld(false, false, 0, 100));
	EXPECT_FALSE(ComputeMirrorHeld(false, true, 110, 100));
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

// [MGOOOOOO] A held actor's record tells no age, so its new mirror goes by what it ran and by its actor's.
TEST(HeldActor, ANewMirrorRunsAHeldStateOnceAndOnlyForAYoungActor)
{
	EXPECT_FALSE(ComputeHeldStateRan(true, false, 3, 8)) << "entered after the first tic";
	EXPECT_TRUE(ComputeHeldStateRan(true, true, 3, 8)) << "run as its first tic's";
	EXPECT_TRUE(ComputeHeldStateRan(true, false, 9, 8)) << "a joiner's";
	EXPECT_TRUE(ComputeHeldStateRan(true, false, 0, 8)) << "older than told";
	EXPECT_FALSE(ComputeHeldStateRan(true, false, 8, 8));
	EXPECT_FALSE(ComputeHeldStateRan(false, true, 0, 8)) << "one here before";
}

// [Doruk-Aksoy] Told 16 tics late of a loop of 20, the mirror has 2 tics left in the state the server entered again and leaves in 6.
TEST(HeldActor, AMirrorHeldToTheEndRunsItsLastFramesOnlyWhereARemovalWouldBeTold)
{
	EXPECT_TRUE(ComputeHeldRunsLast(1, 35, true, 1)) << "its hold ended with its last tic";
	EXPECT_TRUE(ComputeHeldRunsLast(35, 35, true, 1)) << "let go in tics no record told of";
	EXPECT_FALSE(ComputeHeldRunsLast(36, 35, true, 40)) << "removed";
	EXPECT_TRUE(ComputeHeldRunsLast(1, 35, false, 1)) << "an item that ran out";
	EXPECT_FALSE(ComputeHeldRunsLast(2, 35, false, 1)) << "one picked up";
	EXPECT_TRUE(ComputeHeldRunsLast(4, 35, false, 4)) << "or let go in a gap";
}

TEST(HeldActor, AMirrorTheServerLappedStaysAsLongAsItDoes)
{
	EXPECT_EQ(ComputeLappedStay(102, 106, 100), 6);
	EXPECT_EQ(ComputeLappedStay(106, 106, 100), -1);
	EXPECT_EQ(ComputeLappedStay(107, 106, 100), -1);
	EXPECT_EQ(ComputeLappedStay(-1, 106, 100), -1);
	EXPECT_EQ(ComputeLappedStay(99, 100, 100), -1);
	EXPECT_EQ(ComputeLappedStay(102, -1, 100), -1);
}
