// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/ways_compute.h"
#include "features/smart-chase/computation/flood_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

using namespace zx::smartchase;

namespace {

WayPoint At(int x, int y, int z = 0) { return WayPoint{ x * kUnit, y * kUnit, z * kUnit }; }

// [Doruk-Aksoy] Two rooms with a solid wall at x = 320 between them, and walls strewn about by a seed.
struct Rooms
{
	Grid grid;
	Links links;
	Pockets pockets;

	explicit Rooms(unsigned seed = 0)
	{
		const int w = 640 * kUnit, h = 640 * kUnit;
		grid = ComputeGrid(0, 0, w, h, 1 << 20);
		std::vector<Wall> walls = { { 0, 0, w, 0 }, { w, 0, w, h }, { w, h, 0, h }, { 0, h, 0, 0 }, { w / 2, 0, w / 2, h } };
		std::mt19937 rng(seed);
		for (int k = 0; k < 8 && seed != 0; k++)
		{
			const int x = (int)(rng() % 640u) * kUnit, y = (int)(rng() % 640u) * kUnit;
			walls.push_back(Wall{ x, y, x + ((int)(rng() % 241u) - 120) * kUnit, y + ((int)(rng() % 241u) - 120) * kUnit });
		}
		const Rect whole = { 0, 0, grid.w - 1, grid.h - 1 };
		ComputeLinks(grid, walls, {}, 20 * kUnit, whole, links);
		ComputePockets(grid, links, whole, pockets);
	}
	int Cell(int x, int y) const { return ComputeCellAt(grid, x * kUnit, y * kUnit); }
	void Join(const std::vector<Way> &ways) { ComputeJumps(grid, pockets, ways, links.jumps); }
	Way Straight(int from, int to, int length) const { return Way{ from, to, -1, { At(0, 0), At(length, 0) }, At(0, 0), 31, 64, 0, Hold(), Through() }; }
};

// [Doruk-Aksoy] The shortest distances by going over every step until none gets shorter.
std::vector<int> Slowly(const Rooms &rooms, int source)
{
	std::vector<int> dist((size_t)rooms.grid.Cells(), 1 << 20);
	dist[(size_t)source] = 0;
	for (bool more = true; more;)
	{
		more = false;
		auto reach = [&](int from, int to, int cost) {
			if (dist[(size_t)from] + cost < dist[(size_t)to])
			{
				dist[(size_t)to] = dist[(size_t)from] + cost;
				more = true;
			}
		};
		for (int cell = 0; cell < rooms.grid.Cells(); cell++)
			for (int d = 0; d < 8; d++)
				if (rooms.links.dirs[(size_t)cell] >> d & 1)
					reach(cell, cell + kDirY[d] * rooms.grid.w + kDirX[d], (d & 1) ? kDiagonal : kStraight);
		for (const Jump &jump : rooms.links.jumps.list)
			reach(jump.to, jump.from, jump.cost);
	}
	return dist;
}

std::vector<uint16_t> Near(const Rooms &rooms, const CellWindow &window, int source)
{
	Flood flood;
	int budget = 1 << 30;
	flood.Start(window.Size(), { window.NodeOf(source) }, {});
	flood.Run(window, budget);
	std::vector<uint16_t> out;
	for (int cell = 0; cell < rooms.grid.Cells(); cell++)
		out.push_back(window.NodeOf(cell) < 0 ? kUnreached : flood.dist[(size_t)window.NodeOf(cell)]);
	return out;
}

} // namespace

TEST(SmartChaseWays, CostCountsAsTheMapsDo)
{
	const std::vector<WayPoint> path = { At(0, 0), At(64, 0), At(96, 32), At(96, 128) };
	EXPECT_EQ(ComputeWayCost(path, 0), 2 * kStraight + kDiagonal + 3 * kStraight);
	EXPECT_EQ(ComputeWayCost(path, 1), kDiagonal + 3 * kStraight);
	EXPECT_EQ(ComputeWayCost(path, 3), 1);
	EXPECT_EQ(ComputeWayCost({ At(0, 0), At(9000, 0) }, 0), kMostJump);
}

TEST(SmartChaseWays, PlaceIsTheNearestPointAtItsHeight)
{
	const std::vector<WayPoint> path = { At(0, 0), At(16, 0), At(32, 0, 100), At(48, 0) };
	EXPECT_EQ(ComputeWayPlace(path, 13 * kUnit, 4 * kUnit, 0, 48 * kUnit, 24 * kUnit), 1);
	EXPECT_EQ(ComputeWayPlace(path, 32 * kUnit, 0, 90 * kUnit, 48 * kUnit, 24 * kUnit), 2);
	EXPECT_EQ(ComputeWayPlace(path, 0, 48 * kUnit, 0, 48 * kUnit, 24 * kUnit), 0);
	EXPECT_EQ(ComputeWayPlace(path, 0, 49 * kUnit, 0, 48 * kUnit, 24 * kUnit), -1);
	EXPECT_EQ(ComputeWayPlace(path, 0, 0, 500 * kUnit, 48 * kUnit, 24 * kUnit), -1);
}

TEST(SmartChaseWays, NextIsAStrideAhead)
{
	const std::vector<WayPoint> path = { At(0, 0), At(8, 0), At(16, 0), At(24, 0), At(32, 0) };
	EXPECT_EQ(ComputeWayNext(path, 0, 0, 0, 8 * kUnit), 1);
	EXPECT_EQ(ComputeWayNext(path, 0, 0, 0, 20 * kUnit), 3);
	EXPECT_EQ(ComputeWayNext(path, 1, 11 * kUnit, 20 * kUnit, 8 * kUnit), 2) << "beside it, still ahead";
	EXPECT_EQ(ComputeWayNext(path, 3, 24 * kUnit, 0, 20 * kUnit), 4);
	EXPECT_EQ(ComputeWayNext(path, 4, 32 * kUnit, 0, 20 * kUnit), 4);
}

TEST(SmartChaseWays, SameEndsMayBeAFewCellsApart)
{
	const Rooms rooms;
	const int a = rooms.Cell(48, 48), b = rooms.Cell(500, 500);
	EXPECT_TRUE(ComputeSameEnds(rooms.grid, a, b, a + 3, b - 3));
	EXPECT_FALSE(ComputeSameEnds(rooms.grid, a, b, a + 5, b));
	EXPECT_FALSE(ComputeSameEnds(rooms.grid, a, b, a, b - 5));
	EXPECT_FALSE(ComputeSameEnds(rooms.grid, a, b, b, a));
}

TEST(SmartChaseWays, AreasFeedOneAnotherOneWay)
{
	std::vector<int32_t> areas = { 3 };
	ComputeFeeding({ { 1, 2 }, { 2, 3 }, { 3, 4 }, { 0, 3 }, { 5, 6 } }, areas);
	EXPECT_EQ(areas, (std::vector<int32_t>{ 3, 2, 1 }));
	ComputeFeeding({}, areas);
	EXPECT_EQ(areas.size(), 3u);
}

TEST(SmartChaseWays, LandingTakenForLongRestsTheWay)
{
	Hold hold = Hold();
	int now = 1000;
	for (; now <= 1000 + kMostHeld; now += 5)
		EXPECT_TRUE(ComputeWaitsForLanding(hold, true, now));
	EXPECT_FALSE(ComputeWaitsForLanding(hold, true, now));
	EXPECT_EQ(hold.until, now + kWayRest);
	// [Doruk-Aksoy] A free spot ends the rest, and a gap starts the count again.
	EXPECT_FALSE(ComputeWaitsForLanding(hold, false, now + 1));
	EXPECT_EQ(hold.until, 0);
	EXPECT_TRUE(ComputeWaitsForLanding(hold, true, now + 5000));
	EXPECT_EQ(hold.since, now + 5000);
}

TEST(SmartChaseWays, LineIsCrossedFromItsFront)
{
	// [Doruk-Aksoy] Going north, its right and so its front is east.
	const Wall line = { 100 * kUnit, 0, 100 * kUnit, 200 * kUnit };
	const std::pair<WayPoint, WayPoint> middle = ComputeLineCrossing(line, 130 * kUnit, 90 * kUnit, 5, 40 * kUnit, 8 * kUnit);
	EXPECT_EQ(middle.first.x, 140 * kUnit);
	EXPECT_EQ(middle.second.x, 92 * kUnit);
	EXPECT_EQ(middle.first.y, 90 * kUnit);
	EXPECT_EQ(middle.second.y, 90 * kUnit);
	EXPECT_EQ(middle.second.z, 5);
	EXPECT_EQ(ComputeLineCrossing(line, 0, 1 * kUnit, 0, 40 * kUnit, 8 * kUnit).first.y, 40 * kUnit) << "away from its end";
	const Wall little = { 0, 0, 32 * kUnit, 0 };
	EXPECT_EQ(ComputeLineCrossing(little, 0, 0, 0, 40 * kUnit, 8 * kUnit).first.x, 16 * kUnit) << "its middle";
	const Wall none = { 7, 7, 7, 7 };
	EXPECT_EQ(ComputeLineCrossing(none, 0, 0, 0, 40 * kUnit, 8 * kUnit).first.x, 7);
}

TEST(SmartChaseWays, FloodGoesOverAWay)
{
	Rooms rooms;
	const int left = rooms.Cell(208, 304), right = rooms.Cell(432, 304), player = rooms.Cell(560, 304), monster = rooms.Cell(80, 304);
	const CellWindow bare(rooms.grid, rooms.links, player, 127);
	EXPECT_EQ(bare.jumps, nullptr);
	EXPECT_EQ(Near(rooms, bare, player)[(size_t)monster], kUnreached);

	rooms.Join({ rooms.Straight(left, right, 224) });
	const CellWindow window(rooms.grid, rooms.links, player, 127);
	const std::vector<uint16_t> dist = Near(rooms, window, player);
	EXPECT_EQ(dist[(size_t)right], 4 * kStraight);
	EXPECT_EQ(dist[(size_t)left], (4 + 7) * kStraight);
	EXPECT_EQ(dist[(size_t)monster], (4 + 7 + 4) * kStraight);
	EXPECT_EQ(Near(rooms, CellWindow(rooms.grid, rooms.links, monster, 127), monster)[(size_t)player], kUnreached) << "it leads one way";

	Flood flood;
	int budget = 1 << 30;
	const PocketGraph graph(rooms.grid, rooms.pockets, &rooms.links.jumps);
	flood.Start(graph.Size(), { ComputePocketNode(rooms.grid, rooms.pockets, player) }, {});
	flood.Run(graph, budget);
	EXPECT_EQ(flood.dist[(size_t)ComputePocketNode(rooms.grid, rooms.pockets, left)], flood.dist[(size_t)ComputePocketNode(rooms.grid, rooms.pockets, right)] + 7 * kStraight);

	rooms.Join({});
	EXPECT_TRUE(rooms.links.jumps.cells.empty());
	EXPECT_EQ(PocketGraph(rooms.grid, rooms.pockets, &rooms.links.jumps).jumps, nullptr);
}

TEST(SmartChaseWays, AWayOutOfTheWindowIsPassedBy)
{
	Rooms rooms;
	const int player = rooms.Cell(400, 304);
	rooms.Join({ rooms.Straight(rooms.Cell(48, 304), rooms.Cell(432, 304), 384) });
	EXPECT_EQ(Near(rooms, CellWindow(rooms.grid, rooms.links, player, 4), player)[(size_t)rooms.Cell(48, 304)], kUnreached);
}

TEST(SmartChaseWays, WindowsWithWaysAreExact)
{
	std::mt19937 rng(99);
	for (unsigned seed = 1; seed <= 40; seed++)
	{
		Rooms rooms(seed);
		std::vector<Way> ways;
		for (int k = 0; k < 6; k++)
			ways.push_back(rooms.Straight((int)(rng() % (unsigned)rooms.grid.Cells()), (int)(rng() % (unsigned)rooms.grid.Cells()), (int)(rng() % 400u) + 1));
		rooms.Join(ways);
		const int player = rooms.Cell((int)(rng() % 640u), (int)(rng() % 640u));
		const std::vector<int> right = Slowly(rooms, player);
		const std::vector<uint16_t> dist = Near(rooms, CellWindow(rooms.grid, rooms.links, player, 127), player);
		for (int cell = 0; cell < rooms.grid.Cells(); cell++)
			ASSERT_EQ(dist[(size_t)cell], std::min(right[(size_t)cell], (int)kUnreached)) << "seed " << seed << " cell " << cell;
	}
}

TEST(SmartChaseTrail, KeepsPlacesAPartAndStartsOverAfterALeap)
{
	Trail trail;
	EXPECT_TRUE(trail.Empty());
	EXPECT_TRUE(trail.Note(At(0, 0)));
	EXPECT_FALSE(trail.Note(At(8, 8)));
	EXPECT_TRUE(trail.Note(At(8, 8, 20)));
	EXPECT_TRUE(trail.Note(At(24, 8, 20)));
	EXPECT_EQ(trail.Last().x, 24 * kUnit);
	std::vector<WayPoint> path;
	EXPECT_FALSE(trail.Arrive(0, 5, false, path)) << "the first known place";
	EXPECT_TRUE(trail.Note(At(400, 8, 20)));
	EXPECT_FALSE(trail.Arrive(0, 9, false, path)) << "it did not walk there";
}

TEST(SmartChaseTrail, TellsAWalkTheMapsDoNotKnow)
{
	Trail trail;
	std::vector<WayPoint> path;
	trail.Note(At(0, 0));
	EXPECT_FALSE(trail.Arrive(0, 5, false, path));
	trail.Note(At(20, 0));
	EXPECT_FALSE(trail.Arrive(0, 6, true, path)) << "the maps link it";
	trail.Note(At(40, 0));
	trail.since[0].off = true;
	trail.Note(At(60, 0));
	EXPECT_TRUE(trail.Arrive(0, 8, true, path)) << "linked, but walked over something else";
	ASSERT_EQ(path.size(), 3u);
	EXPECT_EQ(path[0].x, 20 * kUnit);
	EXPECT_EQ(path[2].x, 60 * kUnit);
	trail.Note(At(80, 0));
	EXPECT_TRUE(trail.Arrive(0, 9, false, path)) << "another area";
	EXPECT_EQ(path.size(), 2u);
	trail.since[0].off = true;
	trail.Note(At(100, 0));
	EXPECT_FALSE(trail.Arrive(0, 9, true, path)) << "back where it was";
	EXPECT_FALSE(trail.since[0].off);
	EXPECT_EQ(trail.since[1].cell, -1) << "each size has its own";
}

TEST(SmartChaseTrail, ForgetsAWalkTooLong)
{
	Trail trail;
	std::vector<WayPoint> path;
	trail.Note(At(0, 0));
	trail.Arrive(0, 5, false, path);
	for (int k = 1; k <= 200; k++)
		trail.Note(At(k * 12, 0));
	EXPECT_TRUE(trail.PathSince(0, path));
	EXPECT_EQ(path.size(), 201u);
	for (int k = 201; k <= 300; k++)
		trail.Note(At(k * 12, 0));
	EXPECT_FALSE(trail.PathSince(0, path));
	EXPECT_TRUE(path.empty());
	EXPECT_FALSE(trail.Arrive(0, 6, false, path));
	trail.Note(At(301 * 12, 0));
	EXPECT_TRUE(trail.Arrive(0, 7, false, path));
	EXPECT_EQ(path.size(), 2u);
}
