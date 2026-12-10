// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/lump-prefix/computation/lumpprefix_compute.h"

#include <gtest/gtest.h>

using namespace zx::lumpprefix;

TEST(LumpPrefix, SeeksStayInsideTheLump)
{
	EXPECT_EQ(ComputePrefixSeek(100, 40, 10, 0), 10);
	EXPECT_EQ(ComputePrefixSeek(100, 40, 10, 1), 50);
	EXPECT_EQ(ComputePrefixSeek(100, 40, -10, 2), 90);
	// [Doruk-Aksoy] A PNG chunk's length past the end, as a corrupt file gives, stops at the end.
	EXPECT_EQ(ComputePrefixSeek(100, 40, 1000, 1), 100);
	EXPECT_EQ(ComputePrefixSeek(100, 40, -50, 1), 0);
	EXPECT_EQ(ComputePrefixSeek(100, 40, 100, 0), 100);
}

TEST(LumpPrefix, ReadsStopAtTheLumpsEnd)
{
	EXPECT_EQ(ComputePrefixReadCount(100, 0, 33), 33);
	EXPECT_EQ(ComputePrefixReadCount(100, 90, 33), 10);
	EXPECT_EQ(ComputePrefixReadCount(100, 100, 4), 0);
}

TEST(LumpPrefix, AReadPastTheUnpackedStartNeedsTheWholeLump)
{
	EXPECT_FALSE(ComputePrefixNeedsWhole(2048, 0, 2048));
	EXPECT_FALSE(ComputePrefixNeedsWhole(2048, 2040, 8));
	EXPECT_TRUE(ComputePrefixNeedsWhole(2048, 2041, 8));
	EXPECT_FALSE(ComputePrefixNeedsWhole(2048, 2048, 0));
}
