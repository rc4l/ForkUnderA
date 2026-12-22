// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fileio/computation/memseek_compute.h"

#include <gtest/gtest.h>

#include <cstdio>

using namespace zx::fileio;

// [Doruk-Aksoy] ZDCMP2's Organic.it hung libxmp's loader, which sized the song by seeking its end and was answered one byte short.
TEST(MemorySeek, TheEndIsReachedNotTheLastByte)
{
	long to = -1;
	ASSERT_TRUE(ComputeMemorySeek(0, SEEK_END, 10, 100, to));
	EXPECT_EQ(100, to);
	ASSERT_TRUE(ComputeMemorySeek(100, SEEK_SET, 0, 100, to));
	EXPECT_EQ(100, to);
}

// [Doruk-Aksoy] A seek outside the data fails and moves nothing, where the reader clamped it and said it had worked.
TEST(MemorySeek, OutsideTheDataFailsAndMovesNothing)
{
	long to = 42;
	EXPECT_FALSE(ComputeMemorySeek(101, SEEK_SET, 0, 100, to));
	EXPECT_FALSE(ComputeMemorySeek(-1, SEEK_SET, 0, 100, to));
	EXPECT_FALSE(ComputeMemorySeek(1, SEEK_END, 0, 100, to));
	EXPECT_FALSE(ComputeMemorySeek(-11, SEEK_CUR, 10, 100, to));
	EXPECT_EQ(42, to);
}

TEST(MemorySeek, EachOriginCountsFromItsPlace)
{
	long to = -1;
	ASSERT_TRUE(ComputeMemorySeek(5, SEEK_SET, 50, 100, to));
	EXPECT_EQ(5, to);
	ASSERT_TRUE(ComputeMemorySeek(-5, SEEK_CUR, 50, 100, to));
	EXPECT_EQ(45, to);
	ASSERT_TRUE(ComputeMemorySeek(-30, SEEK_END, 50, 100, to));
	EXPECT_EQ(70, to);
}
