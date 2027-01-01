// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/byways_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

using namespace zx::smartchase;

namespace {

Wall Units(int ax, int ay, int bx, int by) { return Wall{ ax * kUnit, ay * kUnit, bx * kUnit, by * kUnit }; }

// [Doruk-Aksoy] A level with every cell's distance to one target cell, found by walking the links back.
struct Level
{
	Grid grid;
	Links links;
	std::vector<int> dist;

	Level(int w, int h, std::vector<Wall> walls)
	{
		grid = ComputeGrid(0, 0, w * kUnit, h * kUnit, 1 << 20);
		for (const Wall &wall : { Units(0, 0, w, 0), Units(w, 0, w, h), Units(w, h, 0, h), Units(0, h, 0, 0) })
			walls.push_back(wall);
		ComputeLinks(grid, walls, {}, 20 * kUnit, Rect{ 0, 0, grid.w - 1, grid.h - 1 }, links);
	}
	int Cell(int x, int y) const { return ComputeCellAt(grid, x * kUnit, y * kUnit); }
	void Target(int cell)
	{
		dist.assign((size_t)grid.Cells(), kUnreached);
		dist[(size_t)cell] = 0;
		for (bool again = true; again;)
		{
			again = false;
			for (int c = 0; c < grid.Cells(); c++)
				for (int d = 0; d < 8; d++)
				{
					if (!(links.dirs[(size_t)c] >> d & 1))
						continue;
					const int by = dist[(size_t)(c + kDirY[d] * grid.w + kDirX[d])] + ((d & 1) ? kDiagonal : kStraight);
					if (by < dist[(size_t)c])
					{
						dist[(size_t)c] = by;
						again = true;
					}
				}
		}
	}
	int Dist(int cell) const { return dist[(size_t)cell]; }
	unsigned Dirs(int cell) const
	{
		unsigned dirs = 0;
		for (int d = 0; d < 8; d++)
			if ((links.dirs[(size_t)cell] >> d & 1) && Dist(cell + kDirY[d] * grid.w + kDirX[d]) + ((d & 1) ? kDiagonal : kStraight) == Dist(cell))
				dirs |= 1u << d;
		return dirs;
	}
	std::vector<int> Ahead(int cell, int most) const { return ComputeAhead(grid, cell, most, 8, [this](int at) { return Dirs(at); }); }
	bool Walks(const std::vector<int> &path) const
	{
		for (size_t k = 1; k < path.size(); k++)
		{
			int d = 0;
			while (d < 8 && path[k - 1] + kDirY[d] * grid.w + kDirX[d] != path[k])
				d++;
			if (d == 8 || !(links.dirs[(size_t)path[k - 1]] >> d & 1))
				return false;
		}
		return true;
	}
};

// [Doruk-Aksoy] Two halls joined at both ends, the target at the far end nearer the south one, and a dead end off the start.
Level Halls()
{
	return Level(1600, 1200, { Units(400, 300, 1200, 300), Units(400, 800, 1200, 800), Units(400, 300, 400, 800), Units(1200, 300, 1200, 800) });
}

} // namespace

TEST(SmartChaseByways, AheadGoesDownTheMapToTheTarget)
{
	Level level = Halls();
	const int from = level.Cell(200, 400), to = level.Cell(1400, 200);
	level.Target(to);
	const std::vector<int> ahead = level.Ahead(from, 200);
	ASSERT_FALSE(ahead.empty());
	EXPECT_EQ(ahead.back(), to);
	EXPECT_NE(ahead.front(), from);
	EXPECT_EQ(level.Ahead(from, 5).size(), 5u);
	EXPECT_TRUE(level.Ahead(to, 5).empty());
}

TEST(SmartChaseByways, RoundTheOtherSideOfABlock)
{
	Level level = Halls();
	const int from = level.Cell(200, 400), to = level.Cell(1400, 200);
	level.Target(to);
	const auto dist = [&level](int cell) { return level.Dist(cell); };
	const std::vector<int> ahead = level.Ahead(from, 60);
	// [Doruk-Aksoy] Past the block both ways lead on from the east side.
	const std::vector<int> along(ahead.begin(), ahead.begin() + 34);
	const std::vector<Stop> stops = ComputeByways(level.grid, level.links, from, along, 9, 8, 500, 5000);
	EXPECT_EQ(stops[0].cell, from);
	EXPECT_EQ(stops[0].cost, 0);
	for (size_t k = 1; k < stops.size(); k++)
	{
		EXPECT_GE(stops[k].cost, stops[k - 1].cost);
		EXPECT_LE(stops[k].cost, 500);
	}
	const int stop = ComputeRejoins(stops, level.Dist(from), level.Dist(along.back()), 500, dist);
	ASSERT_NE(stop, 0);
	const std::vector<int> path = ComputePath(stops, stop);
	EXPECT_EQ(path.front(), from);
	EXPECT_EQ(path.back(), stops[(size_t)stop].cell);
	EXPECT_TRUE(level.Walks(path));
	bool north = false;
	for (const int cell : path)
		north |= level.grid.RowOf(cell) >= level.grid.RowOf(level.Cell(800, 820));
	EXPECT_TRUE(north);
	// [Doruk-Aksoy] Keeping less off, it goes beside the shortest way.
	const std::vector<Stop> beside = ComputeByways(level.grid, level.links, from, along, 2, 8, 500, 5000);
	const int lane = ComputeRejoins(beside, level.Dist(from), level.Dist(along.back()), 500, dist);
	ASSERT_NE(lane, 0);
	EXPECT_LT(beside[(size_t)lane].cost, stops[(size_t)stop].cost);
	// [Doruk-Aksoy] It is longer than that allows.
	EXPECT_EQ(ComputeRejoins(stops, level.Dist(from), level.Dist(along.back()), 10, dist), 0);
}

TEST(SmartChaseByways, AnOpenHallBehindDoesNotUseUpTheStops)
{
	Level level(2400, 1200, { Units(1200, 300, 2000, 300), Units(1200, 800, 2000, 800), Units(1200, 300, 1200, 800), Units(2000, 300, 2000, 800) });
	const int from = level.Cell(1000, 400);
	level.Target(level.Cell(2200, 200));
	const auto dist = [&level](int cell) { return level.Dist(cell); };
	const std::vector<int> ahead = level.Ahead(from, 34);
	const int here = level.Dist(from), goal = level.Dist(ahead.back()), more = 130;
	const std::vector<Stop> all = ComputeByways(level.grid, level.links, from, ahead, 9, 8, here - goal + more, 800);
	EXPECT_EQ(ComputeRejoins(all, here, goal, more, dist), 0);
	const std::vector<Stop> stops = ComputeByways(level.grid, level.links, from, ahead, 9, 8, here - goal + more, 800, dist, here + more);
	for (const Stop &stop : stops)
		EXPECT_LE(stop.cost + level.Dist(stop.cell), here + more);
	const int stop = ComputeRejoins(stops, here, goal, more, dist);
	ASSERT_NE(stop, 0);
	EXPECT_TRUE(level.Walks(ComputePath(stops, stop)));
}

TEST(SmartChaseByways, SetsOutFromBesideABendOfTheShortestWay)
{
	Level level(3200, 1600, { Units(1100, 380, 2100, 380), Units(2100, 380, 2100, 1160), Units(2100, 1160, 1100, 1160), Units(1100, 1160, 1100, 380) });
	level.Target(level.Cell(2950, 760));
	const auto dist = [&level](int cell) { return level.Dist(cell); };
	for (int x = 700; x <= 1020; x += 32)
		for (int y = 500; y <= 660; y += 32)
		{
			const int from = level.Cell(x, y);
			const std::vector<int> ahead = level.Ahead(from, 40);
			const int here = level.Dist(from), goal = level.Dist(ahead.back()), more = 85;
			const std::vector<Stop> stops = ComputeByways(level.grid, level.links, from, ahead, 9, 8, here - goal + more, 1500, dist, here + more);
			const int stop = ComputeRejoins(stops, here, goal, more, dist);
			ASSERT_NE(stop, 0) << x << ", " << y << " among " << stops.size();
			EXPECT_TRUE(level.Walks(ComputePath(stops, stop)));
		}
}

TEST(SmartChaseByways, NoStopTwiceAndNoneTooMany)
{
	Level level = Halls();
	const int from = level.Cell(200, 400);
	const std::vector<Stop> stops = ComputeByways(level.grid, level.links, from, {}, 2, 8, 300, 5000);
	std::set<int> cells;
	for (const Stop &stop : stops)
		cells.insert(stop.cell);
	EXPECT_EQ(cells.size(), stops.size());
	EXPECT_EQ(ComputeByways(level.grid, level.links, from, {}, 2, 8, 300, 40).size(), 40u);
}

TEST(SmartChaseByways, NeverSetsOutBackwards)
{
	Level level(1000, 1000, {});
	const int from = level.Cell(500, 500), w = level.grid.w;
	const std::vector<Stop> stops = ComputeByways(level.grid, level.links, from, {}, 2, 0, 7, 100);
	std::set<int> cells;
	for (const Stop &stop : stops)
		cells.insert(stop.cell);
	EXPECT_EQ(cells, (std::set<int>{ from, from + w, from + w - 1, from - 1, from - w - 1, from - w }));
}

TEST(SmartChaseByways, ACellFoundAgainForLessCountsOnce)
{
	Grid grid;
	grid.w = grid.h = 4;
	Links links;
	links.dirs.assign(16, 0);
	// [Doruk-Aksoy] By three slants to (3, 1) for 21, first found, and by four straight steps for 20.
	links.dirs[0] = 1u << 0 | 1u << 1;
	links.dirs[5] = 1u << 1;
	links.dirs[10] = 1u << 7;
	links.dirs[1] = links.dirs[2] = 1u << 0;
	links.dirs[3] = 1u << 2;
	const std::vector<Stop> stops = ComputeByways(grid, links, 0, {}, 2, 8, 100, 100);
	ASSERT_EQ(stops.size(), 7u);
	EXPECT_EQ(stops.back().cell, 7);
	EXPECT_EQ(stops.back().cost, 20);
	EXPECT_EQ(ComputePath(stops, 6), (std::vector<int>{ 0, 1, 2, 3, 7 }));
}

TEST(SmartChaseByways, StaysOnItsLayer)
{
	Grid grid;
	grid.w = grid.h = 2;
	grid.layers = 2;
	Links links;
	// [Doruk-Aksoy] A link out of the last row of the first layer would lead onto the second.
	links.dirs.assign(8, 1u << 2);
	const std::vector<Stop> stops = ComputeByways(grid, links, 0, {}, 2, 8, 100, 100);
	ASSERT_EQ(stops.size(), 2u);
	EXPECT_EQ(stops[1].cell, 2);
}

TEST(SmartChaseByways, AWrongTurnLeadsAwayAndBack)
{
	Level level = Halls();
	const int from = level.Cell(200, 200), to = level.Cell(1400, 200);
	level.Target(to);
	const auto dist = [&level](int cell) { return level.Dist(cell); };
	const std::vector<Stop> stops = ComputeByways(level.grid, level.links, from, level.Ahead(from, 24), 2, 8, 100, 5000);
	std::set<int> picked;
	for (uint32_t roll = 0; roll < 50; roll++)
	{
		const int stop = ComputeAstray(stops, level.Dist(from), 40, 100, roll, dist);
		ASSERT_NE(stop, 0);
		const Stop &at = stops[(size_t)stop];
		EXPECT_GE(at.cost, 40);
		EXPECT_GE(level.Dist(at.cell), level.Dist(from) + at.cost / 2);
		picked.insert(stop);
	}
	EXPECT_GT(picked.size(), 5u);
	EXPECT_EQ(ComputeAstray(stops, level.Dist(from), 400, 500, 3, dist), 0);
	// [Doruk-Aksoy] Down a drop the way back is longer than the way there.
	EXPECT_EQ(ComputeAstray(stops, level.Dist(from), 40, 100, 3, [&level](int cell) { return level.Dist(cell) + 200; }), 0);
}

TEST(SmartChaseByways, ARoughPlaceIsNearTheTargetButNotAtIt)
{
	Level level = Halls();
	const int from = level.Cell(1000, 200), to = level.Cell(1400, 200);
	level.Target(to);
	const auto dist = [&level](int cell) { return level.Dist(cell); };
	const std::vector<Stop> stops = ComputeByways(level.grid, level.links, from, {}, 2, 8, 100, 5000);
	for (uint32_t roll = 0; roll < 20; roll++)
	{
		const int stop = ComputeRough(stops, 40, roll, dist);
		ASSERT_NE(stop, 0);
		EXPECT_LE(level.Dist(stops[(size_t)stop].cell), 40);
		EXPECT_GE(level.Dist(stops[(size_t)stop].cell), 20);
	}
	EXPECT_EQ(ComputeRough(stops, 40, 3, [](int) { return 1000; }), 0);
}

TEST(SmartChaseByways, FollowsAPath)
{
	Level level = Halls();
	const int from = level.Cell(200, 200), to = level.Cell(1400, 1000);
	level.Target(to);
	std::vector<int> path = level.Ahead(from, 200);
	path.insert(path.begin(), from);
	EXPECT_EQ(ComputePathAt(path, 0, path[5], 14), 5);
	EXPECT_EQ(ComputePathAt(path, 6, path[5], 14), -1);
	EXPECT_EQ(ComputePathAt(path, 0, path[20], 14), -1);
	EXPECT_EQ(ComputePathAt(path, (int)path.size() - 1, path.back(), 14), (int)path.size() - 1);
	int64_t x, y;
	ComputeCellMiddle(level.grid, from, x, y);
	const int reach = ComputePathReach(level.grid, level.links, path, 1, x, y, 14);
	EXPECT_GT(reach, 1);
	EXPECT_LE(reach, 14);
	EXPECT_EQ(ComputePathReach(level.grid, level.links, path, (int)path.size() - 1, x, y, 14), -1);
	EXPECT_EQ(ComputePathReach(level.grid, level.links, path, (int)path.size(), x, y, 14), -1);
}
