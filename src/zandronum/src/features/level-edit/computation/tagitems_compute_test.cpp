// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/tagitems_compute.h"

#include <vector>

#include <gtest/gtest.h>

namespace {

struct Item { int target, tag; };

TEST(PackedTags, KeepsEachTargetsRunAndDropsTheRest)
{
	std::vector<Item> items = { { 0, 7 }, { 0, 8 }, { -1, -1 }, { 2, 7 }, { -1, -1 }, { 1, 9 }, { 1, 10 }, { -1, -1 } };
	int starts[4] = { 0, 5, 3, 2 };
	ASSERT_EQ(zx::leveledit::ComputePackedTags(items.data(), items.size(), starts, 4), 5u);
	EXPECT_EQ(items[2].target, 2);
	EXPECT_EQ(items[4].tag, 10);
	EXPECT_EQ(starts[0], 0);
	EXPECT_EQ(starts[1], 3);
	EXPECT_EQ(starts[2], 2);
	EXPECT_EQ(starts[3], -1) << "whose items are all gone";
}

} // namespace
