// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehframes_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

TEST(DehFrames, ASavedFrameNumberRoundTrips)
{
	int frame = -1;
	EXPECT_TRUE(ComputeDehFrameFromSaveCount(ComputeDehFrameSaveCount(5000), &frame));
	EXPECT_EQ(frame, 5000);
	EXPECT_TRUE(ComputeDehFrameFromSaveCount(ComputeDehFrameSaveCount(0), &frame));
	EXPECT_EQ(frame, 0);
}

TEST(DehFrames, AActorsOwnStatesAndTheNullMarkerAreNoFrame)
{
	int frame = -1;
	EXPECT_FALSE(ComputeDehFrameFromSaveCount(3, &frame));
	EXPECT_FALSE(ComputeDehFrameFromSaveCount(127, &frame));
	EXPECT_EQ(frame, -1);
}

TEST(DehFrames, AnOwningClassSetsTheWantedFlash)
{
	EXPECT_EQ(ComputeSafeFlashPick(true, true, false, false), kFlashWanted);
	EXPECT_EQ(ComputeSafeFlashPick(true, true, true, false), kFlashWanted);
}

TEST(DehFrames, AnOwnedFlashPastItsClassFallsBackUnlessNumbered)
{
	EXPECT_EQ(ComputeSafeFlashPick(true, false, false, true), kFlashBase);
	EXPECT_EQ(ComputeSafeFlashPick(true, false, true, true), kFlashDehNumbered);
	EXPECT_EQ(ComputeSafeFlashPick(true, false, true, false), kFlashBase);
}

// [Doruk-Aksoy] A DSDHacked flash no class owns: the frame `index` past its number, as UZDoom's dehExtStates lookup, where the patch made one.
TEST(DehFrames, AnUnownedNumberedFlashTakesTheNumberedFrame)
{
	EXPECT_EQ(ComputeSafeFlashPick(false, false, true, true), kFlashDehNumbered);
	EXPECT_EQ(ComputeSafeFlashPick(false, false, true, false), kFlashBase);
	EXPECT_EQ(ComputeSafeFlashPick(false, false, false, false), kFlashBase);
}

TEST(DehFrames, AFrameTheClientTakesGoesByClassAndOffset)
{
	EXPECT_EQ(ComputeFrameWire(true, true, true), kFrameWireClassOffset);
	EXPECT_EQ(ComputeFrameWire(true, true, false), kFrameWireClassOffset);
}

// [Doruk-Aksoy] A DSDHacked frame no class owns, or one a DeHackEd patch gave a thing from an unrelated class, which a client would refuse by class.
TEST(DehFrames, ANumberedFrameTheClientWouldRefuseGoesByNumber)
{
	EXPECT_EQ(ComputeFrameWire(false, false, true), kFrameWireDehNumber);
	EXPECT_EQ(ComputeFrameWire(true, false, true), kFrameWireDehNumber);
}

TEST(DehFrames, AnUnnumberedFrameKeepsTheOldRule)
{
	EXPECT_EQ(ComputeFrameWire(true, false, false), kFrameWireClassOffset);
	EXPECT_EQ(ComputeFrameWire(false, false, false), kFrameWireNone);
}
