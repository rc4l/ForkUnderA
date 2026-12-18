// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "generation_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] The holder's own generation is the reference's occupant, an older one gone.
TEST(SnapshotGeneration, AReferenceAtItsHoldersGenerationIsTheSameAndAnOlderOneGone)
{
	EXPECT_EQ(SNAPGEN_SAME, ComputeGenerationOf(7, 7, true));
	EXPECT_EQ(SNAPGEN_GONE, ComputeGenerationOf(6, 7, true));
	EXPECT_EQ(SNAPGEN_PENDING, ComputeGenerationOf(8, 7, true));
}

// [Kaori-Chani] A byte's wrap: 255 is the generation before 0, and 0 the one after 255.
TEST(SnapshotGeneration, TheOrderHoldsAcrossTheBytesWrap)
{
	EXPECT_EQ(SNAPGEN_GONE, ComputeGenerationOf(255, 0, true));
	EXPECT_EQ(SNAPGEN_PENDING, ComputeGenerationOf(0, 255, true));
	EXPECT_EQ(SNAPGEN_PENDING, ComputeGenerationOf(200, 73, true));
	EXPECT_EQ(SNAPGEN_GONE, ComputeGenerationOf(73, 200, true));
}

// [Kaori-Chani] A holder this client never saw, a legacy actor's id, resolves as it did before.
TEST(SnapshotGeneration, AHolderNeverSeenIsTheReferencesOwn)
{
	EXPECT_EQ(SNAPGEN_SAME, ComputeGenerationOf(3, 9, false));
}

// [Kaori-Chani] Only an id present at both captures can change occupant between them.
TEST(SnapshotGeneration, AnOccupantChangesWhereItsIdWasPresentAndItsGenerationMoved)
{
	EXPECT_TRUE(ComputeOccupantChanged(true, 4, 5));
	EXPECT_TRUE(ComputeOccupantChanged(true, 255, 0));
	EXPECT_FALSE(ComputeOccupantChanged(true, 5, 5));
	EXPECT_FALSE(ComputeOccupantChanged(false, 4, 5));
	EXPECT_FALSE(ComputeOccupantChanged(true, 5, 5 + 256));
}
