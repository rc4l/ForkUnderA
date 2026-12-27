// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/flood_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

using namespace zx::smartchase;

namespace {

Wall Units(int ax, int ay, int bx, int by) { return Wall{ ax * kUnit, ay * kUnit, bx * kUnit, by * kUnit }; }

struct Level
{
	Grid grid;
	Links links;
	Pockets pockets;

	Level(int w, int h, std::vector<Wall> walls, int radius = 20)
	{
		grid = ComputeGrid(0, 0, w * kUnit, h * kUnit, 1 << 20);
		for (const Wall &wall : { Units(0, 0, w, 0), Units(w, 0, w, h), Units(w, h, 0, h), Units(0, h, 0, 0) })
			walls.push_back(wall);
		const Rect whole = { 0, 0, grid.w - 1, grid.h - 1 };
		ComputeLinks(grid, walls, {}, radius * kUnit, whole, links);
		ComputePockets(grid, links, whole, pockets);
	}
	int Cell(int x, int y) const { return ComputeCellAt(grid, x * kUnit, y * kUnit); }
	int Node(int cell) const { return ComputePocketNode(grid, pockets, cell); }
};

template <class G> void RunAll(Flood &flood, const G &graph)
{
	int budget = 1 << 30;
	flood.Run(graph, budget);
	ASSERT_TRUE(flood.Done());
}

// [Doruk-Aksoy] A pillar of a wall that opens only at the top.
std::vector<Wall> Baffle() { return { Units(320, 0, 320, 540) }; }

std::vector<Wall> Scatter(unsigned seed, int size)
{
	std::mt19937 rng(seed);
	std::vector<Wall> walls;
	for (int k = 0; k < 14; k++)
	{
		const int x = (int)(rng() % (unsigned)size), y = (int)(rng() % (unsigned)size);
		walls.push_back(Units(x, y, x + (int)(rng() % 241) - 120, y + (int)(rng() % 241) - 120));
	}
	return walls;
}

} // namespace

TEST(SmartChaseFlood, OpenFloorCostsTheStraightWay)
{
	const Level level(640, 640, {});
	const int middle = level.Cell(320, 320);
	const CellWindow window(level.grid, level.links, middle, 100);
	Flood flood;
	flood.Start(window.Size(), { window.NodeOf(middle) }, {});
	RunAll(flood, window);
	const int far = level.Cell(500, 400);
	EXPECT_EQ(ComputeStraightCost(level.grid, far, middle), flood.dist[(size_t)window.NodeOf(far)]);
	EXPECT_EQ(0, flood.dist[(size_t)window.NodeOf(middle)]);
	EXPECT_EQ(kUnreached, flood.dist[(size_t)window.NodeOf(0)]);
	EXPECT_EQ(0u, ComputeNearDirs(window, flood.dist, middle, 0));
	EXPECT_EQ(0u, ComputeNearDirs(window, flood.dist, 0, 0));
}

TEST(SmartChaseFlood, TheWayRoundAWallLeadsAwayFirst)
{
	const Level level(640, 640, Baffle());
	const int target = level.Cell(400, 100), walker = level.Cell(240, 100);
	const CellWindow window(level.grid, level.links, target, 100);
	Flood flood;
	flood.Start(window.Size(), { window.NodeOf(target) }, {});
	RunAll(flood, window);
	const unsigned near = ComputeNearDirs(window, flood.dist, walker, 0);
	EXPECT_NE(0u, near & (1u << 2));
	EXPECT_EQ(0u, near & 1u);
	// [Doruk-Aksoy] Slack lets in a step at the wall that gains a little, which costs 3 more than it saves.
	EXPECT_EQ(0u, ComputeNearDirs(window, flood.dist, walker, 2) & 1u);
	EXPECT_NE(0u, ComputeNearDirs(window, flood.dist, walker, 3) & 1u);
	EXPECT_GT(flood.dist[(size_t)window.NodeOf(walker)], 4 * ComputeStraightCost(level.grid, walker, target));

	const PocketGraph pockets(level.grid, level.pockets);
	Flood coarse;
	coarse.Start(pockets.Size(), { level.Node(target) }, {});
	RunAll(coarse, pockets);
	const unsigned far = ComputeFarDirs(level.grid, level.links, level.pockets, coarse.dist, walker, 0);
	// [Doruk-Aksoy] Inside its own block the first step may go sideways, but one leads up along the wall.
	EXPECT_NE(0u, far & (1u << 1 | 1u << 2 | 1u << 3));
	EXPECT_EQ(0u, far & (1u << 5 | 1u << 6 | 1u << 7));
}

// [Doruk-Aksoy] Open cells only go on from where they were reached, which must cost no node its shortest way.
TEST(SmartChaseFlood, GoingOnlyOnwardFindsEveryShortestWay)
{
	for (unsigned seed = 100; seed < 160; seed++)
	{
		const int size = 1200;
		const Level level(size, size, seed == 100 ? std::vector<Wall>() : Scatter(seed, size));
		std::mt19937 rng(seed);
		const int middle = level.Cell((int)(rng() % size), (int)(rng() % size)), other = level.Cell((int)(rng() % size), (int)(rng() % size));
		const CellWindow window(level.grid, level.links, middle, 12);
		std::vector<int> sources = { window.NodeOf(middle) };
		if (seed % 2 && window.NodeOf(other) >= 0)
			sources.push_back(window.NodeOf(other));
		// [Doruk-Aksoy] Every step from every cell tried until none is shorter any more.
		std::vector<uint16_t> plain((size_t)window.Size(), kUnreached);
		for (int node : sources)
			plain[(size_t)node] = 0;
		for (bool shorter = true; shorter;)
		{
			shorter = false;
			for (int node = 0; node < window.Size(); node++)
			{
				if (plain[(size_t)node] == kUnreached)
					continue;
				const int i = node & ((1 << window.shift) - 1), j = node >> window.shift, cell = window.first + j * level.grid.w + i;
				for (int d = 0; d < 8; d++)
				{
					const int to = level.links.dirs[(size_t)cell] >> d & 1 ? window.NodeOf(cell + kDirY[d] * level.grid.w + kDirX[d]) : -1;
					const int cost = plain[(size_t)node] + (d & 1 ? kDiagonal : kStraight);
					if (to < 0 || cost >= plain[(size_t)to])
						continue;
					plain[(size_t)to] = (uint16_t)cost;
					shorter = true;
				}
			}
		}
		Flood flood;
		// [Doruk-Aksoy] Used once before, from elsewhere, so nothing of that may be left.
		flood.Start(window.Size(), { window.Size() / 2 }, {});
		RunAll(flood, window);
		flood.Start(window.Size(), sources, {});
		RunAll(flood, window);
		ASSERT_EQ(plain, flood.dist) << seed;
	}
}

TEST(SmartChaseFlood, SeveralPlayersEachDrawTheirOwn)
{
	const Level level(640, 640, {});
	const CellWindow window(level.grid, level.links, level.Cell(320, 320), 100);
	const int left = level.Cell(80, 320), right = level.Cell(560, 320), walker = level.Cell(180, 320);
	Flood flood;
	flood.Start(window.Size(), { window.NodeOf(left), window.NodeOf(right), window.NodeOf(left) }, {});
	RunAll(flood, window);
	EXPECT_EQ(ComputeStraightCost(level.grid, walker, left), flood.dist[(size_t)window.NodeOf(walker)]);
}

TEST(SmartChaseFlood, ABudgetSplitsTheSameMap)
{
	const Level level(900, 900, Scatter(3, 900));
	const PocketGraph graph(level.grid, level.pockets);
	const int source = level.Node(level.Cell(450, 450));
	Flood whole, parts;
	whole.Start(graph.Size(), { source }, {});
	RunAll(whole, graph);
	parts.Start(graph.Size(), { source }, {});
	int turns = 0;
	while (!parts.Done())
	{
		int budget = 7;
		parts.Run(graph, budget);
		EXPECT_GE(budget, 0);
		turns++;
	}
	EXPECT_GT(turns, 3);
	EXPECT_EQ(whole.dist, parts.dist);
	EXPECT_EQ(whole.Settled(), parts.Settled());
}

TEST(SmartChaseFlood, EndsOnceEveryWantedNodeIsSettled)
{
	const Level level(3200, 640, {});
	const PocketGraph graph(level.grid, level.pockets);
	const int source = level.Node(level.Cell(100, 320)), near = level.Node(level.Cell(300, 320));
	Flood all, some;
	all.Start(graph.Size(), { source }, {});
	RunAll(all, graph);
	some.Start(graph.Size(), { source }, { near, near });
	RunAll(some, graph);
	EXPECT_LT(some.Settled() * 3, all.Settled());
	EXPECT_EQ(all.dist[(size_t)near], some.dist[(size_t)near]);
	// [Doruk-Aksoy] One it can never reach leaves it to spread everywhere.
	some.Start(graph.Size(), { source }, { 0 });
	RunAll(some, graph);
	EXPECT_EQ(all.dist, some.dist);
}

// [Doruk-Aksoy] The close and wide maps ask for the cells monsters stand on, in the same way.
TEST(SmartChaseFlood, AWindowEndsOnceEveryWantedCellIsSettled)
{
	const Level level(1600, 1600, Baffle());
	const int middle = level.Cell(800, 800), near = level.Cell(900, 800);
	const CellWindow window(level.grid, level.links, middle, 100);
	const std::vector<int> sources = { window.NodeOf(middle) };
	Flood all, some;
	all.Start(window.Size(), sources, {});
	RunAll(all, window);
	some.Start(window.Size(), sources, { window.NodeOf(near) });
	RunAll(some, window);
	EXPECT_LT(some.Settled() * 3, all.Settled());
	EXPECT_TRUE(some.Final(window.NodeOf(near)));
	EXPECT_EQ(all.dist[(size_t)window.NodeOf(near)], some.dist[(size_t)window.NodeOf(near)]);
	EXPECT_EQ(ComputeNearDirs(window, all.dist, near, 0), ComputeNearDirs(window, some.dist, near, 0));
}

TEST(SmartChaseFlood, ALimitEndsItSoonAfterAndWhatItSettledIsFinal)
{
	const Level level(3200, 640, {});
	const PocketGraph graph(level.grid, level.pockets);
	const int source = level.Node(level.Cell(100, 320)), near = level.Node(level.Cell(500, 320)), past = level.Node(level.Cell(2500, 320));
	Flood all, some;
	all.Start(graph.Size(), { source }, {});
	RunAll(all, graph);
	EXPECT_TRUE(all.Final(0));
	EXPECT_TRUE(all.Final(past));
	const unsigned to = all.dist[(size_t)near] + 20u;
	some.Start(graph.Size(), { source }, { near, past }, to);
	RunAll(some, graph);
	EXPECT_LT(some.Settled() * 3, all.Settled());
	EXPECT_TRUE(some.Final(near));
	EXPECT_FALSE(some.Final(past));
	EXPECT_FALSE(some.Final(0));
	for (size_t node = 0; node < all.dist.size(); node++)
		EXPECT_TRUE(!some.Final((int)node) || all.dist[node] == some.dist[node]);
	// [Doruk-Aksoy] Ended on its last wanted node, which is final as well.
	some.Start(graph.Size(), { source }, { past });
	RunAll(some, graph);
	EXPECT_TRUE(some.Final(past));
	EXPECT_FALSE(some.Final(0));
	// [Doruk-Aksoy] With nothing wanted a limit means nothing.
	some.Start(graph.Size(), { source }, {}, 10);
	RunAll(some, graph);
	EXPECT_EQ(all.dist, some.dist);
}

TEST(SmartChaseFlood, AMapStartsOverCleanInWhateverBufferItGot)
{
	const Level level(1024, 1024, {});
	const PocketGraph graph(level.grid, level.pockets);
	const int source = level.Node(level.Cell(512, 512)), corner = level.Node(level.Cell(48, 48)), near = level.Node(level.Cell(560, 512));
	Flood fresh, flood;
	fresh.Start(graph.Size(), { corner }, { near });
	RunAll(fresh, graph);
	Distances kept;
	for (int round = 0; round < 3; round++)
	{
		// [Doruk-Aksoy] Ended before every wanted node, whose marks must not count in the next one.
		flood.Start(graph.Size(), { source }, { corner, near });
		int few = 5;
		flood.Run(graph, few);
		EXPECT_FALSE(flood.Done());
		flood.Start(graph.Size(), { corner }, { near });
		RunAll(flood, graph);
		EXPECT_EQ(fresh.dist, flood.dist);
		EXPECT_EQ(fresh.Settled(), flood.Settled());
		kept.Swap(flood);
		EXPECT_EQ(fresh.dist, kept.dist);
	}
}

TEST(SmartChaseFlood, FollowingTheDirectionsArrives)
{
	std::mt19937 rng(5);
	int walks = 0;
	for (unsigned seed = 20; seed < 60; seed++)
	{
		// [Doruk-Aksoy] An odd and an even number of cells, so blocks end inside and past the grid.
		const int size = 900 + (int)(seed % 2) * 32;
		const Level level(size, size, Scatter(seed, size));
		const int target = level.Cell(size / 2, size / 2);
		if (level.links.dirs[(size_t)target] == 0)
			continue;
		const CellWindow window(level.grid, level.links, target, 9);
		const PocketGraph graph(level.grid, level.pockets);
		Flood near, far;
		near.Start(window.Size(), { window.NodeOf(target) }, {});
		RunAll(near, window);
		far.Start(graph.Size(), { level.Node(target) }, {});
		RunAll(far, graph);
		for (int k = 0; k < 60; k++)
		{
			int cell = level.Cell((int)(rng() % (unsigned)size), (int)(rng() % (unsigned)size));
			if (far.dist[(size_t)level.Node(cell)] == kUnreached)
			{
				EXPECT_EQ(0u, ComputeFarDirs(level.grid, level.links, level.pockets, far.dist, cell, 0));
				continue;
			}
			walks++;
			int left = 2000;
			while (level.Node(cell) != level.Node(target) && --left > 0)
			{
				unsigned dirs = ComputeNearDirs(window, near.dist, cell, 0);
				if (dirs == 0)
					dirs = ComputeFarDirs(level.grid, level.links, level.pockets, far.dist, cell, 0);
				ASSERT_NE(0u, dirs);
				int d = (int)(rng() % 8);
				while (!(dirs >> d & 1))
					d = (d + 1) & 7;
				ASSERT_TRUE(level.links.dirs[(size_t)cell] >> d & 1);
				cell += kDirY[d] * level.grid.w + kDirX[d];
			}
			ASSERT_GT(left, 0) << seed;
		}
	}
	EXPECT_GT(walks, 500);
}

TEST(SmartChaseFlood, ThroughAPocketWhereOneCellLeadsOut)
{
	Grid grid;
	grid.w = 5;
	grid.h = 3;
	Links links;
	links.dirs.assign(15, 0);
	// [Doruk-Aksoy] From cell 0 the way out is up to 5, across to 6 and east to 7.
	links.dirs[0] = 1 << 2;
	links.dirs[5] = 1 << 6 | 1 << 0;
	links.dirs[6] = 1 << 4 | 1 << 0;
	links.dirs[7] = 1 << 4;
	// [Doruk-Aksoy] The last column's block is one cell wide and the last row's one high.
	links.dirs[9] = 1 << 2;
	links.dirs[14] = 1 << 6;
	Pockets pockets;
	ComputePockets(grid, links, Rect{ 0, 0, 4, 2 }, pockets);
	const PocketGraph graph(grid, pockets);
	Flood flood;
	flood.Start(graph.Size(), { ComputePocketNode(grid, pockets, 7) }, {});
	RunAll(flood, graph);
	EXPECT_EQ(1u << 2, ComputeFarDirs(grid, links, pockets, flood.dist, 0, 0));
	EXPECT_EQ(1u << 0, ComputeFarDirs(grid, links, pockets, flood.dist, 5, 0));
	EXPECT_EQ(1u << 0, ComputeFarDirs(grid, links, pockets, flood.dist, 6, 0));
	EXPECT_EQ(0u, ComputeFarDirs(grid, links, pockets, flood.dist, 7, 0));
	flood.Start(graph.Size(), { ComputePocketNode(grid, pockets, 14) }, {});
	RunAll(flood, graph);
	EXPECT_EQ(1u << 2, ComputeFarDirs(grid, links, pockets, flood.dist, 9, 0));
	EXPECT_EQ(0u, ComputeFarDirs(grid, links, pockets, flood.dist, 14, 0));
}

// [Doruk-Aksoy] A lift is as far as its wait, going on it and off again, so a way round no longer than that is taken instead.
TEST(SmartChaseFlood, ARunningLiftCostsItsWait)
{
	Level level(1280, 640, {});
	const int target = level.Cell(1200, 320), walker = level.Cell(100, 320);
	auto costs = [&](uint16_t &near, uint16_t &far) {
		const CellWindow window(level.grid, level.links, target, 60);
		Flood flood;
		flood.Start(window.Size(), { window.NodeOf(target) }, {});
		RunAll(flood, window);
		near = flood.dist[(size_t)window.NodeOf(walker)];
		const unsigned dirs = ComputeNearDirs(window, flood.dist, walker, 0);
		EXPECT_NE(0u, dirs);
		const PocketGraph graph(level.grid, level.pockets);
		flood.Start(graph.Size(), { level.Node(target) }, {});
		RunAll(flood, graph);
		far = flood.dist[(size_t)level.Node(walker)];
		EXPECT_NE(0u, ComputeFarDirs(level.grid, level.links, level.pockets, flood.dist, walker, 0));
	};
	uint16_t near, far, nearWait, farWait;
	costs(near, far);
	level.grid.waits.assign((size_t)level.grid.Cells(), 0);
	for (int y = 16; y < 640; y += 32)
		for (int x = 592; x < 720; x += 32)
			level.grid.waits[(size_t)level.Cell(x, y)] = 1;
	costs(nearWait, farWait);
	EXPECT_EQ(near + 2 * kLiftWait, nearWait);
	EXPECT_EQ(far + 2 * kLiftWait, farWait);
	// [Doruk-Aksoy] With the north end left out of the lift the longer way round it wins.
	for (int x = 592; x < 720; x += 32)
		for (int y = 400; y < 640; y += 32)
			level.grid.waits[(size_t)level.Cell(x, y)] = 0;
	costs(nearWait, farWait);
	EXPECT_LT(nearWait, near + 2 * kLiftWait);
	EXPECT_LT(farWait, far + 2 * kLiftWait);
}

TEST(SmartChaseFlood, WindowsStopAtTheirEdge)
{
	const Level level(1600, 640, {});
	const int middle = level.Cell(320, 320);
	const CellWindow window(level.grid, level.links, middle, 3);
	// [Doruk-Aksoy] Seven rows of seven cells, each row numbered as eight.
	EXPECT_EQ(56, window.Size());
	EXPECT_EQ(-1, window.NodeOf(level.Cell(320 + 4 * 32, 320)));
	EXPECT_EQ(-1, window.NodeOf(level.Cell(320 - 4 * 32, 320)));
	EXPECT_EQ(-1, window.NodeOf(level.Cell(320, 320 + 4 * 32)));
	EXPECT_EQ(-1, window.NodeOf(level.Cell(320, 320 - 4 * 32)));
	Flood flood;
	flood.Start(window.Size(), { window.NodeOf(middle) }, {});
	RunAll(flood, window);
	EXPECT_EQ(49, flood.Settled());
	EXPECT_EQ(0u, ComputeNearDirs(window, flood.dist, level.Cell(800, 320), 0));
	EXPECT_NE(0u, ComputeNearDirs(window, flood.dist, level.Cell(320 + 3 * 32, 320), 0));
}

TEST(SmartChaseFlood, DirectionsTowardAnOffset)
{
	EXPECT_EQ(8, ComputeDirToward(0, 0));
	for (int d = 0; d < 8; d++)
		EXPECT_EQ(d, ComputeDirToward(kDirX[d] * 100, kDirY[d] * 100));
	EXPECT_EQ(0, ComputeDirToward(100, 41));
	EXPECT_EQ(1, ComputeDirToward(100, 42));
	EXPECT_EQ(2, ComputeDirToward(-41, 100));
	EXPECT_EQ(3, ComputeDirToward(-42, 100));
	EXPECT_EQ(8, ComputeTurnBetween(0, 3));
	EXPECT_EQ(0, ComputeTurnBetween(1u << 3, 3));
	EXPECT_EQ(1, ComputeTurnBetween(1u << 7, 0));
	EXPECT_EQ(2, ComputeTurnBetween(1u << 4 | 1u << 2, 0));
	EXPECT_EQ(4, ComputeTurnBetween(1u << 4, 0));
}

TEST(SmartChaseFlood, NodesInUseAreForgottenInTime)
{
	NodeUse use;
	EXPECT_FALSE(use.Sized());
	use.Reset(10);
	EXPECT_TRUE(use.Sized());
	use.Note(3, 100);
	use.Note(7, 100);
	use.Note(3, 150);
	EXPECT_EQ(2, use.Count());
	std::vector<int> out;
	use.Collect(150, 50, out);
	EXPECT_EQ((std::vector<int>{ 3, 7 }), out);
	out.clear();
	use.Collect(151, 50, out);
	EXPECT_EQ(std::vector<int>{ 3 }, out);
	use.Note(7, 152);
	out.clear();
	use.Collect(152, 50, out);
	EXPECT_EQ((std::vector<int>{ 3, 7 }), out);
}
