// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
#include "gtest/gtest.h"
#include "features/zscript/computation/blocklayout_compute.h"

using zs::BlockPart;
using zs::ComputeBlockLayout;

TEST(BlockLayout, APartAfterAnOddCountOfSmallerOnesStartsOnItsOwnAlignment)
{
	// [rc4l] Three instructions of 4 bytes, then pointers of 8: UBSan caught the pointers at offset 12.
	const BlockPart parts[] = { { 3, 4, 4 }, { 2, 8, 8 } };
	size_t at[2];
	EXPECT_EQ(ComputeBlockLayout(parts, 2, at), 32u);
	EXPECT_EQ(at[0], 0u);
	EXPECT_EQ(at[1], 16u);
}

TEST(BlockLayout, PartsAlreadyAlignedAndEmptyOnesTakeNoPadding)
{
	const BlockPart parts[] = { { 2, 4, 4 }, { 0, 8, 8 }, { 1, 8, 8 }, { 3, 2, 2 } };
	size_t at[4];
	EXPECT_EQ(ComputeBlockLayout(parts, 4, at), 22u);
	EXPECT_EQ(at[1], 8u);
	EXPECT_EQ(at[2], 8u);
	EXPECT_EQ(at[3], 16u);
	EXPECT_EQ(ComputeBlockLayout(parts, 0, at), 0u);
}
