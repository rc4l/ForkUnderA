// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/groupindex_compute.h"

#include <gtest/gtest.h>

#include <cstddef>   // [Doruk-Aksoy] NULL

#include <vector>

using namespace zx::gamecopy;

TEST(GroupIndex, EachKeysValuesInInputOrder)
{
	// [Doruk-Aksoy] Sectors 2 and 0 followed by 3D floor sectors 7, 8 and 9, sector 2 by two of them.
	const int key[4] = { 2, 0, 2, 2 };
	const int value[4] = { 7, 8, 9, 7 };
	std::vector<int> start, entries;
	ComputeGroupIndex(key, value, 4, 3, start, entries);
	ASSERT_EQ(start.size(), 4u);
	EXPECT_EQ(start[0], 0); EXPECT_EQ(start[1], 1); EXPECT_EQ(start[2], 1); EXPECT_EQ(start[3], 4);
	EXPECT_EQ(entries, (std::vector<int>{ 8, 7, 9, 7 }));
}

TEST(GroupIndex, KeysOutOfRangeAreLeftOut)
{
	// [Doruk-Aksoy] A plane that follows no sector has key -1.
	const int key[3] = { -1, 1, 5 };
	const int value[3] = { 4, 5, 6 };
	std::vector<int> start, entries;
	ComputeGroupIndex(key, value, 3, 2, start, entries);
	EXPECT_EQ(start, (std::vector<int>{ 0, 0, 1 }));
	EXPECT_EQ(entries, (std::vector<int>{ 5 }));
}

TEST(GroupIndex, NoKeysGivesOneEmptyStart)
{
	std::vector<int> start = { 3, 3 }, entries = { 1 };
	ComputeGroupIndex(NULL, NULL, 0, 0, start, entries);
	EXPECT_EQ(start, (std::vector<int>{ 0 }));
	EXPECT_TRUE(entries.empty());
}

TEST(GroupMembers, EachValueOnceAcrossKeys)
{
	// [Doruk-Aksoy] Sectors 0 and 2 moved; 3D floor sector 7 follows sector 2 twice and is taken once.
	const int key[4] = { 2, 0, 2, 2 };
	const int value[4] = { 1, 0, 2, 1 };
	std::vector<int> start, entries, out;
	ComputeGroupIndex(key, value, 4, 3, start, entries);
	std::vector<unsigned> visit(3, 0);
	const int moved[3] = { 0, 2, 0 };
	ComputeGroupMembers(moved, 3, start, entries, visit, 1, out);
	EXPECT_EQ(out, (std::vector<int>{ 0, 1, 2 }));
	out.clear();
	ComputeGroupMembers(moved, 1, start, entries, visit, 1, out);
	EXPECT_TRUE(out.empty());
	ComputeGroupMembers(moved, 1, start, entries, visit, 2, out);
	EXPECT_EQ(out, (std::vector<int>{ 0 }));
}

TEST(GroupMembers, KeysAndValuesOutOfRangeAreLeftOut)
{
	const int key[2] = { 0, 1 };
	const int value[2] = { 5, -1 };
	std::vector<int> start, entries, out;
	ComputeGroupIndex(key, value, 2, 2, start, entries);
	std::vector<unsigned> visit(2, 0);
	const int moved[4] = { -1, 0, 1, 2 };
	ComputeGroupMembers(moved, 4, start, entries, visit, 1, out);
	EXPECT_TRUE(out.empty());
}
