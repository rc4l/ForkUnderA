// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: statecode_compute_test.cpp
//
// Description: Tests for statecode_compute: class codes keep their packing,
// and a DeHackEd frame no class in the chain owns still reaches a client.
//
//-----------------------------------------------------------------------------

#include "statecode_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

TEST(StateCodeCompute, ClassCodesKeepTheRecordsPacking)
{
	EXPECT_EQ(6u, ComputeStateCodeMaxDepth(kQStateLayout));
	EXPECT_EQ(14u, ComputeStateCodeMaxDepth(kCosStateLayout));
	EXPECT_EQ(0, ComputeStateCodeForClass(kQStateLayout, 0, 0));
	EXPECT_EQ((2 << 13) | 5, ComputeStateCodeForClass(kQStateLayout, 2, 5));
	EXPECT_EQ((6 << 13) | 0x1FFF, ComputeStateCodeForClass(kQStateLayout, 6, 0x1FFF));
	EXPECT_EQ(0x3005, ComputeStateCodeForClass(kCosStateLayout, 3, 5));
}

TEST(StateCodeCompute, AClassCodePastTheLayoutIsRefused)
{
	EXPECT_EQ(-1, ComputeStateCodeForClass(kQStateLayout, 7, 0));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kQStateLayout, 0, 0x2000));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kQStateLayout, 0, -1));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kCosStateLayout, 15, 0));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kCosStateLayout, 0, 0x1000));
}

// [Doruk-Aksoy] Legacy of Rust's Ghoul dies in DSDHacked pool frames (1100 to 1566), which its class does not own.
TEST(StateCodeCompute, ALegacyOfRustDeathFrameRoundTrips)
{
	const int code = ComputeStateCodeForDehFrame(kQStateLayout, 1566);
	ASSERT_NE(-1, code);
	EXPECT_NE(0xFFFF, code);
	int frame = -1;
	ASSERT_TRUE(ComputeStateCodeDehFrame(kQStateLayout, (unsigned int)code, &frame));
	EXPECT_EQ(1566, frame);

	const int cos = ComputeStateCodeForDehFrame(kCosStateLayout, 1100);
	ASSERT_NE(-1, cos);
	ASSERT_TRUE(ComputeStateCodeDehFrame(kCosStateLayout, (unsigned int)cos, &frame));
	EXPECT_EQ(1100, frame);
}

TEST(StateCodeCompute, TheLowestAndHighestFramesFit)
{
	int frame = -1;
	ASSERT_TRUE(ComputeStateCodeDehFrame(kQStateLayout, (unsigned int)ComputeStateCodeForDehFrame(kQStateLayout, 0), &frame));
	EXPECT_EQ(0, frame);
	ASSERT_TRUE(ComputeStateCodeDehFrame(kQStateLayout, (unsigned int)ComputeStateCodeForDehFrame(kQStateLayout, 0x1FFE), &frame));
	EXPECT_EQ(0x1FFE, frame);
	EXPECT_EQ(0xFFFE, ComputeStateCodeForDehFrame(kQStateLayout, 0x1FFE));
}

// [Doruk-Aksoy] A frame that would pack to the unknown marker, past the layout or unnumbered stays unsent.
TEST(StateCodeCompute, AFrameOutsideTheLayoutIsNotEncoded)
{
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kQStateLayout, 0x1FFF));
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kQStateLayout, 16000));
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kQStateLayout, -1));
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kCosStateLayout, 0xFFF));
}

TEST(StateCodeCompute, ClassCodesAndTheMarkerAreNotDehFrames)
{
	int frame = 42;
	EXPECT_FALSE(ComputeStateCodeDehFrame(kQStateLayout, 0xFFFF, &frame));
	EXPECT_FALSE(ComputeStateCodeDehFrame(kQStateLayout, (6 << 13) | 3, &frame));
	EXPECT_FALSE(ComputeStateCodeDehFrame(kQStateLayout, 0, &frame));
	EXPECT_FALSE(ComputeStateCodeDehFrame(kCosStateLayout, 0x3005, &frame));
	EXPECT_EQ(42, frame);
}
