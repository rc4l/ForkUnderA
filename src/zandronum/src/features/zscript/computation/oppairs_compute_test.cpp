// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
#include "gtest/gtest.h"
#include "features/zscript/computation/oppairs_compute.h"

using zs::ComputeTopPairs;

TEST(OpPairs, TheTopPairsComeMostFirstWithTiesInOpcodeOrder)
{
	std::vector<uint64_t> counts(256 * 256, 0);
	counts[1 * 256 + 2] = 5;
	counts[3 * 256 + 4] = 9;
	counts[0 * 256 + 7] = 5;
	const auto top = ComputeTopPairs(counts.data(), 2);
	ASSERT_EQ(top.size(), 2u);
	EXPECT_EQ(top[0].First, 3);
	EXPECT_EQ(top[0].Second, 4);
	EXPECT_EQ(top[0].Count, 9u);
	EXPECT_EQ(top[1].First, 0);
	EXPECT_EQ(top[1].Second, 7);
	EXPECT_EQ(ComputeTopPairs(counts.data(), 0).size(), 3u);
	EXPECT_EQ(ComputeTopPairs(counts.data(), 10).size(), 3u);
}

TEST(OpPairs, NoPairsRunGiveNone)
{
	std::vector<uint64_t> counts(256 * 256, 0);
	EXPECT_TRUE(ComputeTopPairs(counts.data(), 0).empty());
}
