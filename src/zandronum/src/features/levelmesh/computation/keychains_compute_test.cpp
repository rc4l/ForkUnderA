// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/keychains_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx::levelmesh;

namespace {

std::vector<int> Items(const KeyChains &chains, int key)
{
	std::vector<int> items;
	for (int i = chains.First(key); i >= 0; i = chains.next[size_t(i)]) items.push_back(i);
	return items;
}

} // namespace

TEST(KeyChains, ItemsStandUnderTheirKeyNewestFirst)
{
	KeyChains chains;
	ComputeChainAdd(chains, 3, 5);
	ComputeChainAdd(chains, 3, 0);
	ComputeChainAdd(chains, 1, 2);
	EXPECT_EQ(Items(chains, 3), (std::vector<int>{ 0, 5 }));
	EXPECT_EQ(Items(chains, 1), (std::vector<int>{ 2 }));
	EXPECT_TRUE(Items(chains, 0).empty());
	EXPECT_TRUE(Items(chains, 9).empty());
	EXPECT_TRUE(Items(chains, -1).empty());
}

TEST(KeyChains, AnItemLeavesFromAnyPlaceAndCanComeBackUnderAnotherKey)
{
	KeyChains chains;
	for (int i = 0; i < 4; i++) ComputeChainAdd(chains, 0, i);
	ComputeChainDrop(chains, 0, 1);
	ComputeChainDrop(chains, 0, 3);
	ComputeChainDrop(chains, 0, 0);
	EXPECT_EQ(Items(chains, 0), (std::vector<int>{ 2 }));
	ComputeChainAdd(chains, 1, 3);
	EXPECT_EQ(Items(chains, 1), (std::vector<int>{ 3 }));
}

TEST(KeyChains, DroppingWhatIsNotThereChangesNothing)
{
	KeyChains chains;
	ComputeChainDrop(chains, 0, 0);
	ComputeChainAdd(chains, 0, 1);
	ComputeChainAdd(chains, 1, 2);
	ComputeChainDrop(chains, 0, 2);
	ComputeChainDrop(chains, 5, 1);
	EXPECT_EQ(Items(chains, 0), (std::vector<int>{ 1 }));
	EXPECT_EQ(Items(chains, 1), (std::vector<int>{ 2 }));
}
