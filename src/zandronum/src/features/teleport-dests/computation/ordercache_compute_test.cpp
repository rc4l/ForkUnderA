// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "ordercache_compute.h"

#include <gtest/gtest.h>

#include <vector>

namespace {

// [Doruk-Aksoy] A search over `world` that counts how often it ran.
struct World
{
	std::vector<int> world;
	int searches = 0;
	ZxOrderCache<int> cache;

	int FirstOver(int least)
	{
		return cache.ComputeFirst([this](std::vector<int> &out) { out = world; ++searches; }, [least](int v) { return v >= least; }, -1);
	}
};

}

TEST(OrderCache, FirstMatchInTheSearchsOrder)
{
	World w;
	w.world = { 3, 9, 7 };
	EXPECT_EQ(9, w.FirstOver(5));
	EXPECT_EQ(3, w.FirstOver(1));
	EXPECT_EQ(-1, w.FirstOver(10));
	EXPECT_EQ(1, w.searches);
}

TEST(OrderCache, SearchesAgainOnlyOnceForgotten)
{
	World w;
	w.world = { 4 };
	EXPECT_EQ(4, w.FirstOver(1));
	w.world = { 8, 4 };
	EXPECT_EQ(4, w.FirstOver(1)) << "still the known list";
	w.cache.Forget();
	EXPECT_EQ(8, w.FirstOver(1));
	EXPECT_EQ(2, w.searches);
}

// [Doruk-Aksoy] A map without exits must not search the world at every step onto a teleporter either.
TEST(OrderCache, AnEmptyAnswerIsKnownToo)
{
	World w;
	EXPECT_EQ(-1, w.FirstOver(1));
	EXPECT_EQ(-1, w.FirstOver(1));
	EXPECT_EQ(1, w.searches);
}
