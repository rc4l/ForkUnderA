// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>
#include <cstddef>
#include <vector>
#include "features/bigmaps/computation/floodfill_compute.h"

using namespace zx::bigmaps;

namespace {

// [Doruk-Aksoy] An undirected graph by adjacency lists, each node's label 0 until a fill claims it.
struct Graph
{
	std::vector<std::vector<int>> links;
	std::vector<int> label;
	int claims = 0;

	explicit Graph(int nodes) : links(nodes), label(nodes, 0) {}
	void Link(int a, int b) { links[a].push_back(b); links[b].push_back(a); }

	void Fill(int start, int num)
	{
		ComputeFloodFill(start,
			[&](int n) { if (label[n] == num) return false; label[n] = num; ++claims; return true; },
			[&](int n, std::vector<int> &out) { out.insert(out.end(), links[n].begin(), links[n].end()); });
	}
};

} // namespace

// [Doruk-Aksoy] Kaori's map had 32,896 connected sectors, and the recursive walk died about 32,000 frames deep.
TEST(FloodFillCompute, AChainFarLongerThanAnyCallStackIsFilled)
{
	const int nodes = 500000;
	Graph g(nodes);
	for (int i = 1; i < nodes; ++i) g.Link(i - 1, i);
	g.Fill(0, 1);
	EXPECT_EQ(nodes, g.claims);
	EXPECT_EQ(1, g.label[nodes - 1]);
}

TEST(FloodFillCompute, OnlyTheStartsRegionIsClaimed)
{
	Graph g(5);
	g.Link(0, 1);
	g.Link(1, 2);
	g.Link(3, 4);
	g.Fill(1, 7);
	EXPECT_EQ((std::vector<int>{7, 7, 7, 0, 0}), g.label);
	g.Fill(4, 8);
	EXPECT_EQ((std::vector<int>{7, 7, 7, 8, 8}), g.label);
}

TEST(FloodFillCompute, ACycleClaimsEachNodeOnce)
{
	Graph g(4);
	g.Link(0, 1);
	g.Link(1, 2);
	g.Link(2, 3);
	g.Link(3, 0);
	g.Link(0, 2);
	g.Fill(2, 1);
	EXPECT_EQ(4, g.claims);
}

TEST(FloodFillCompute, AStartAlreadyClaimedWalksNothing)
{
	Graph g(2);
	g.Link(0, 1);
	g.label[0] = 3;
	g.Fill(0, 3);
	EXPECT_EQ(0, g.claims);
	EXPECT_EQ(0, g.label[1]);
}
