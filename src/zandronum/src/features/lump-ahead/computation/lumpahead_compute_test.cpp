// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/lump-ahead/computation/lumpahead_compute.h"

#include <gtest/gtest.h>

using namespace zx::lumpahead;

TEST(LumpAhead, StoredAndDeflatedLumpsAreReadAhead)
{
	EXPECT_TRUE(ComputeAheadReadable(0, 0));
	EXPECT_TRUE(ComputeAheadReadable(8, 0));
	// [Doruk-Aksoy] Other general-purpose bits, such as the data descriptor's, do not matter.
	EXPECT_TRUE(ComputeAheadReadable(8, 8));
}

TEST(LumpAhead, OtherMethodsAndEncryptedLumpsAreLeftToTheArchive)
{
	EXPECT_FALSE(ComputeAheadReadable(12, 0));	// bzip2
	EXPECT_FALSE(ComputeAheadReadable(14, 0));	// LZMA
	EXPECT_FALSE(ComputeAheadReadable(6, 0));	// implode
	EXPECT_FALSE(ComputeAheadReadable(8, 1));
	EXPECT_FALSE(ComputeAheadReadable(0, 9));
}

TEST(LumpAhead, LengthIsThePrefixOrTheWholeLump)
{
	EXPECT_EQ(ComputeAheadLength(2048, 100000), 2048);
	EXPECT_EQ(ComputeAheadLength(2048, 100), 100);
	EXPECT_EQ(ComputeAheadLength(-1, 100000), 100000);
	EXPECT_EQ(ComputeAheadLength(0, 100), 0);
	EXPECT_EQ(ComputeAheadLength(2048, 0), 0);
	EXPECT_EQ(ComputeAheadLength(-1, -5), 0);
}

TEST(LumpAhead, DataStartsPastTheLocalHeaderNameAndExtra)
{
	EXPECT_EQ(ComputeZipDataStart(1000, 30, 12, 0), 1042);
	EXPECT_EQ(ComputeZipDataStart(0, 30, 20, 36), 86);
}
