// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/areas_compute.h"
#include "features/smart-chase/computation/walklinks_compute.h"
#include "features/smart-chase/computation/flood_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <random>
#include <utility>
#include <vector>

using namespace zx::smartchase;

namespace {

const int64_t kFrac = 65536;

Wall Units(int ax, int ay, int bx, int by) { return Wall{ ax * kUnit, ay * kUnit, bx * kUnit, by * kUnit }; }

Rect Whole(const Grid &grid) { return Rect{ 0, 0, grid.w - 1, grid.h - 1 }; }

// [Doruk-Aksoy] A closed room, its walls first, with whatever else stands in it.
struct Level
{
	Grid grid;
	std::vector<Wall> walls;
	Links links;
	Pockets pockets;
	Areas areas;
	int count = 0;

	Level(int w, int h, const std::vector<Wall> &inner, int radius, const std::vector<StepLine> &steps = {}, int32_t span = 24 * kUnit)
	{
		std::vector<StepPair> pairs;
		ComputeStepPairs(steps, radius * kUnit, span, pairs);
		grid = ComputeGrid(0, 0, w * kUnit, h * kUnit, 1 << 20);
		walls = { Units(0, 0, w, 0), Units(w, 0, w, h), Units(w, h, 0, h), Units(0, h, 0, 0) };
		walls.insert(walls.end(), inner.begin(), inner.end());
		ComputeLinks(grid, walls, pairs, radius * kUnit, Whole(grid), links);
		ComputePockets(grid, links, Whole(grid), pockets);
		count = areas.Build(PocketGraph(grid, pockets));
	}
	int Cell(int x, int y) const { return ComputeCellAt(grid, x * kUnit, y * kUnit); }
	int Area(int x, int y) const { return areas.Of(ComputePocketNode(grid, pockets, Cell(x, y))); }
};

LineFacts Open()
{
	LineFacts line;
	line.twoSided = true;
	line.ceilingFront = line.ceilingBack = 128 * kFrac;
	return line;
}

} // namespace

TEST(SmartChaseLinks, MovedAreasThatMeetBecomeOne)
{
	std::vector<Area> areas;
	ComputeAreaAdded(areas, Area{ 0, 0, 10, 10 });
	ComputeAreaAdded(areas, Area{ 100, 0, 110, 10 });
	ComputeAreaAdded(areas, Area{ 0, 50, 10, 60 });
	ASSERT_EQ(areas.size(), 3u);
	// [Doruk-Aksoy] It meets the second, and only with that the first and third.
	ComputeAreaAdded(areas, Area{ 5, 20, 100, 30 });
	EXPECT_EQ(areas.size(), 4u);
	ComputeAreaAdded(areas, Area{ 60, 10, 105, 50 });
	ASSERT_EQ(areas.size(), 1u);
	EXPECT_EQ(areas[0].minX, 0);
	EXPECT_EQ(areas[0].minY, 0);
	EXPECT_EQ(areas[0].maxX, 110);
	EXPECT_EQ(areas[0].maxY, 60);
	const Area wider = areas[0].Wider(5);
	EXPECT_EQ(wider.minX, -5);
	EXPECT_EQ(wider.minY, -5);
	EXPECT_EQ(wider.maxX, 115);
	EXPECT_EQ(wider.maxY, 65);
}

TEST(SmartChaseLinks, AnAreaIsOnTheGridOnlyWhole)
{
	Grid grid;
	grid.x0 = -kCell;
	grid.y0 = 0;
	grid.w = 4;
	grid.h = 2;
	EXPECT_TRUE(ComputeOnGrid(grid, Area{ -kCell, 0, 3 * kCell, 2 * kCell }));
	EXPECT_FALSE(ComputeOnGrid(grid, Area{ -kCell - 1, 0, 0, 1 }));
	EXPECT_FALSE(ComputeOnGrid(grid, Area{ 0, -1, 1, 1 }));
	EXPECT_FALSE(ComputeOnGrid(grid, Area{ 0, 0, 3 * kCell + 1, 1 }));
	EXPECT_FALSE(ComputeOnGrid(grid, Area{ 0, 0, 1, 2 * kCell + 1 }));
}

TEST(SmartChaseWalkLinks, GridHoldsTheBoxWithACellToSpare)
{
	const Grid grid = ComputeGrid(0, -64 * kUnit, 100 * kUnit, 0, 1000);
	EXPECT_EQ(6, grid.w);
	// [Doruk-Aksoy] Five rows hold it, and one more makes them even.
	EXPECT_EQ(6, grid.h);
	EXPECT_EQ(36, grid.Cells());
	EXPECT_EQ(1 * 6 + 1, ComputeCellAt(grid, 0, -64 * kUnit));
	EXPECT_EQ(0, ComputeCellAt(grid, -1, -64 * kUnit - 1));
	EXPECT_EQ(-1, ComputeCellAt(grid, -kCell - 1, 0));
	EXPECT_EQ(-1, ComputeCellAt(grid, 0, -200 * kUnit));
	EXPECT_EQ(-1, ComputeCellAt(grid, 5000 * kUnit, 0));
	EXPECT_EQ(-1, ComputeCellAt(grid, 0, 5000 * kUnit));
}

TEST(SmartChaseWalkLinks, NoGridForNothingOrTooMuch)
{
	EXPECT_EQ(0, ComputeGrid(1, 0, 0, 1, 1000).Cells());
	EXPECT_EQ(0, ComputeGrid(0, 1, 1, 0, 1000).Cells());
	EXPECT_EQ(0, ComputeGrid(0, 0, 32000 * kUnit, 32000 * kUnit, 1000).Cells());
}

TEST(SmartChaseWalkLinks, CellRectIsClipped)
{
	const Grid grid = ComputeGrid(0, 0, 320 * kUnit, 320 * kUnit, 1000);
	Rect rect;
	ASSERT_TRUE(ComputeCellRect(grid, 0, 32 * kUnit, 64 * kUnit, 9000 * kUnit, rect));
	EXPECT_EQ(1, rect.i0);
	EXPECT_EQ(2, rect.j0);
	EXPECT_EQ(3, rect.i1);
	EXPECT_EQ(grid.h - 1, rect.j1);
	EXPECT_FALSE(ComputeCellRect(grid, 9000 * kUnit, 0, 9001 * kUnit, 1, rect));
	EXPECT_FALSE(ComputeCellRect(grid, 0, 9000 * kUnit, 1, 9001 * kUnit, rect));
}

TEST(SmartChaseWalkLinks, LinesThatStopAWalker)
{
	const int64_t height = 56 * kFrac, step = 24 * kFrac;
	EXPECT_FALSE(ComputeLineIsWall(Open(), height, step));
	EXPECT_TRUE(ComputeLineIsWall(LineFacts(), height, step));
	LineFacts line = Open();
	line.blocks = true;
	EXPECT_TRUE(ComputeLineIsWall(line, height, step));
	line = Open();
	line.teleports = true;
	EXPECT_TRUE(ComputeLineIsWall(line, height, step));
	line = Open();
	line.steep = true;
	EXPECT_TRUE(ComputeLineIsWall(line, height, step));
	line = Open();
	line.floorBack = 24 * kFrac;
	EXPECT_FALSE(ComputeLineIsWall(line, height, step));
	line.floorBack = 25 * kFrac;
	EXPECT_TRUE(ComputeLineIsWall(line, height, step));
	line = Open();
	line.floorFront = 25 * kFrac;
	EXPECT_TRUE(ComputeLineIsWall(line, height, step));
	line = Open();
	line.ceilingBack = 56 * kFrac;
	EXPECT_FALSE(ComputeLineIsWall(line, height, step));
	line.ceilingBack = 55 * kFrac;
	EXPECT_TRUE(ComputeLineIsWall(line, height, step));
	// [Doruk-Aksoy] A solid middle texture is a railing, a bar to walk under or a low sill to climb.
	auto barred = [&](int from, int to, int ceiling) {
		LineFacts facts = Open();
		facts.ceilingFront = ceiling * kFrac;
		facts.bar = true;
		facts.barLow = from * kFrac;
		facts.barHigh = to * kFrac;
		return ComputeLineIsWall(facts, height, step);
	};
	EXPECT_TRUE(barred(0, 40, 128));
	EXPECT_FALSE(barred(56, 80, 128));
	EXPECT_TRUE(barred(55, 80, 128));
	EXPECT_FALSE(barred(0, 24, 128));
	EXPECT_TRUE(barred(0, 24, 79));
	EXPECT_FALSE(barred(-32, -8, 56));
}

TEST(SmartChaseWalkLinks, RampsThatStopAWalker)
{
	const int64_t step = 24 * kFrac, tall = 100 * kFrac;
	// [Doruk-Aksoy] Half as high as it is long: one 47 wide just gets over it, a Mancubus does not, whichever way it faces.
	EXPECT_FALSE(ComputeRampStops(0, -1, 2, 47, tall, step));
	EXPECT_TRUE(ComputeRampStops(0, -1, 2, 48, tall, step));
	EXPECT_TRUE(ComputeRampStops(1, 0, 2, 64, tall, step));
	EXPECT_TRUE(ComputeRampStops(0, 1, -2, 64, tall, step));
	// [Doruk-Aksoy] Across the grid a box meets its end from farther away.
	EXPECT_FALSE(ComputeRampStops(3, 0, 10, 64, tall, step));
	EXPECT_TRUE(ComputeRampStops(3, 3, 10, 64, tall, step));
	// [Doruk-Aksoy] One that rises a step at most is a step.
	EXPECT_FALSE(ComputeRampStops(0, -9, 10, 64, step, step));
	EXPECT_TRUE(ComputeRampStops(0, -9, 10, 64, step + 1, step));
	EXPECT_FALSE(ComputeRampStops(0, 0, 1, 64, tall, step));
}

TEST(SmartChaseWalkLinks, WallSpans)
{
	int64_t lo, hi;
	// [Doruk-Aksoy] A box's edge resting on a wall does not touch it.
	EXPECT_FALSE(ComputeWallSpan(Wall{ 0, 0, 0, 100 }, 20, 20, false, lo, hi));
	EXPECT_FALSE(ComputeWallSpan(Wall{ 0, 0, 0, 100 }, -20, 20, false, lo, hi));
	ASSERT_TRUE(ComputeWallSpan(Wall{ 0, 100, 0, 0 }, 19, 20, false, lo, hi));
	EXPECT_EQ(-20, lo);
	EXPECT_EQ(120, hi);
	// [Doruk-Aksoy] Only the part of a slanted wall under the box counts, whichever way it was drawn.
	for (const Wall &wall : { Wall{ 0, 0, 100, 100 }, Wall{ 100, 100, 0, 0 } })
	{
		ASSERT_TRUE(ComputeWallSpan(wall, 50, 10, false, lo, hi));
		EXPECT_EQ(30, lo);
		EXPECT_EQ(70, hi);
	}
	ASSERT_TRUE(ComputeWallSpan(Wall{ 0, 5, 100, 5 }, 5, 10, true, lo, hi));
	EXPECT_EQ(-10, lo);
	EXPECT_EQ(110, hi);
}

TEST(SmartChaseWalkLinks, AnOpenFloorLinksAllWays)
{
	const Level level(640, 640, {}, 31);
	EXPECT_EQ(255, level.links.dirs[(size_t)level.Cell(320, 320)]);
	EXPECT_EQ(kEdgeWhole, level.links.east[(size_t)level.Cell(320, 320)]);
	EXPECT_NE(0, level.Area(320, 320));
	EXPECT_EQ(level.Area(80, 80), level.Area(560, 560));
	// [Doruk-Aksoy] Nothing leads through the room's walls or off the grid.
	EXPECT_NE(level.Area(320, 320), level.areas.Of(ComputePocketNode(level.grid, level.pockets, 0)));
}

TEST(SmartChaseWalkLinks, NarrowDoorsAreFoundWhereverTheyLie)
{
	for (int at = 200; at < 264; at += 3)
	{
		// [Doruk-Aksoy] A wall across the room with a 64-wide door, which leaves a radius of 31 two units.
		const std::vector<Wall> door = { Units(0, 320, at, 320), Units(at + 64, 320, 640, 320), Units(0, 328, at, 328), Units(at + 64, 328, 640, 328),
			Units(at, 320, at, 328), Units(at + 64, 320, at + 64, 328) };
		const Level fits(640, 640, door, 31);
		EXPECT_EQ(fits.Area(320, 160), fits.Area(320, 480)) << at;
		const Level tooWide(640, 640, door, 33);
		EXPECT_NE(tooWide.Area(320, 160), tooWide.Area(320, 480)) << at;
	}
}

TEST(SmartChaseWalkLinks, ANarrowEdgeKnowsItsMiddle)
{
	// [Doruk-Aksoy] A 64-wide passage from y = 100 to 164 is crossed at 132, 4 units into the cell from 128.
	const Level level(640, 640, { Units(320, 0, 320, 100), Units(320, 164, 320, 640) }, 28);
	const uint8_t edge = level.links.east[(size_t)level.Cell(310, 130)];
	ASSERT_LT(edge, kEdgeShut);
	EXPECT_NEAR(4 * kUnit, ComputeEdgeCrossing(edge), 2);
	EXPECT_EQ(kCell / 2, ComputeEdgeCrossing(kEdgeWhole));
	EXPECT_EQ(kCell / 2, ComputeEdgeCrossing(kEdgeShut));
}

TEST(SmartChaseWalkLinks, ReadingARectAgainMatchesReadingItAll)
{
	std::mt19937 rng(7);
	for (int round = 0; round < 60; round++)
	{
		auto at = [&](int most) { return (int)(rng() % (unsigned)(most + 1)); };
		std::vector<Wall> inner;
		for (int k = 0; k < 12; k++)
		{
			const int x = at(700), y = at(500);
			inner.push_back(Units(x, y, x + at(160) - 80, y + at(160) - 80));
		}
		Level before(700, 500, inner, 20);
		const Wall gone = before.walls.back();
		std::vector<Wall> fewer(inner.begin(), inner.end() - 1);
		const Level after(700, 500, fewer, 20);

		Rect rect;
		const int64_t reach = 20 * kUnit + 1;
		ASSERT_TRUE(ComputeCellRect(before.grid, std::min(gone.ax, gone.bx) - reach, std::min(gone.ay, gone.by) - reach,
			std::max(gone.ax, gone.bx) + reach, std::max(gone.ay, gone.by) + reach, rect));
		ComputeLinks(before.grid, after.walls, {}, 20 * kUnit, rect, before.links);
		ComputePockets(before.grid, before.links, rect, before.pockets);
		ASSERT_EQ(after.links.dirs, before.links.dirs) << round;
		ASSERT_EQ(after.links.east, before.links.east) << round;
		ASSERT_EQ(after.links.north, before.links.north) << round;
		ASSERT_EQ(after.pockets.of, before.pockets.of) << round;
		ASSERT_EQ(after.pockets.links, before.pockets.links) << round;
	}
}

// [Doruk-Aksoy] Which part of a square room each whole unit belongs to for a walker's middle, by trying every one of them; -1 where it cannot stand.
std::vector<int> BruteAreas(const std::vector<Wall> &walls, int size, int radius)
{
	std::vector<int> area((size_t)(size * size), 0);
	for (int n = 0; n < size * size; n++)
	{
		const int64_t x = n % size * kUnit + kUnit / 2, y = n / size * kUnit + kUnit / 2;
		int64_t lo, hi;
		if (std::any_of(walls.begin(), walls.end(), [&](const Wall &wall) { return ComputeWallSpan(wall, x, radius * kUnit, false, lo, hi) && lo < y && y < hi; }))
			area[(size_t)n] = -1;
	}
	int count = 0;
	std::vector<int> stack;
	for (int n = 0; n < size * size; n++)
	{
		if (area[(size_t)n] != 0)
			continue;
		area[(size_t)n] = ++count;
		stack.push_back(n);
		while (!stack.empty())
		{
			const int c = stack.back();
			stack.pop_back();
			for (int step : { 1, -1, size, -size })
			{
				// [Doruk-Aksoy] The room's walls keep every free unit off the edges, so no step wraps.
				if (area[(size_t)(c + step)] == 0)
				{
					area[(size_t)(c + step)] = count;
					stack.push_back(c + step);
				}
			}
		}
	}
	return area;
}

// [Doruk-Aksoy] No way is ever missed, and a gap taken for one, which a pinch inside a single cell can cause, lets a walker 8 units narrower through.
TEST(SmartChaseWalkLinks, AreasMatchABruteSearch)
{
	const int size = 400, radius = 20, closeCall = 8;
	std::mt19937 rng(11);
	auto at = [&](int most) { return (int)(rng() % (unsigned)(most + 1)); };
	auto inside = [&](int v) { return std::max(0, std::min(size, v)); };
	int joined = 0, apart = 0;
	for (int round = 0; round < 40; round++)
	{
		std::vector<Wall> inner;
		for (int k = 0; k < 9; k++)
		{
			// [Doruk-Aksoy] One draw a statement, since compilers order a call's arguments their own way and would test other levels.
			const int x = at(size), y = at(size);
			const int dx = at(300) - 150, dy = at(300) - 150;
			inner.push_back(Units(x, y, inside(x + dx), inside(y + dy)));
		}
		const Level level(size, size, inner, radius);
		const std::vector<int> area = BruteAreas(level.walls, size, radius), narrower = BruteAreas(level.walls, size, radius - closeCall);
		for (int k = 0; k < 400; k++)
		{
			const int ax = at(size - 1), ay = at(size - 1);
			const int bx = at(size - 1), by = at(size - 1);
			const size_t a = (size_t)(ay * size + ax), b = (size_t)(by * size + bx);
			const int la = level.Area(ax, ay), lb = level.Area(bx, by);
			if (area[a] < 0 || area[b] < 0 || la == 0 || lb == 0)
				continue;
			if (area[a] == area[b])
			{
				joined++;
				EXPECT_EQ(la, lb) << "missed in level " << round << ": " << ax << "," << ay << " to " << bx << "," << by;
			}
			if (narrower[a] != narrower[b])
			{
				apart++;
				EXPECT_NE(la, lb) << "no way in level " << round << ": " << ax << "," << ay << " to " << bx << "," << by;
			}
		}
	}
	EXPECT_GT(joined, 1000);
	EXPECT_GT(apart, 20);
}

TEST(SmartChaseWalkLinks, PocketsKeepAWallInsideABlockApart)
{
	Grid grid;
	grid.w = 5;
	grid.h = 3;
	Links links;
	links.dirs.assign(15, 0);
	// [Doruk-Aksoy] Cells 0 and 5 are joined, 1 leads east to 2, and 6 stands alone; the grid's odd column and row end blocks of one cell.
	links.dirs[0] = 1 << 2;
	links.dirs[5] = 1 << 6;
	links.dirs[1] = 1 << 0;
	links.dirs[2] = 1 << 4;
	Pockets pockets;
	ComputePockets(grid, links, Whole(grid), pockets);
	EXPECT_EQ(3, pockets.w);
	EXPECT_EQ(2, pockets.h);
	EXPECT_EQ(0, pockets.of[0]);
	EXPECT_EQ(0, pockets.of[5]);
	EXPECT_EQ(1, pockets.of[1]);
	EXPECT_EQ(3, pockets.of[6]);
	EXPECT_EQ(1, ComputePocketNode(grid, pockets, 1));
	EXPECT_EQ(4, ComputePocketNode(grid, pockets, 2));
	EXPECT_EQ(1u, pockets.links[1]);
	EXPECT_EQ(1u << (4 * 4 + 1), pockets.links[4]);
	Areas areas;
	EXPECT_EQ(1, areas.Build(PocketGraph(grid, pockets)));
	EXPECT_EQ(0, areas.Of(0));
	EXPECT_EQ(1, areas.Of(1));
	EXPECT_EQ(1, areas.Of(4));
}

TEST(SmartChaseWalkLinks, SizeGroups)
{
	auto walker = [](int64_t radius, int64_t height) { return ComputeSizeGroup(radius, height, false); };
	EXPECT_EQ(0, walker(20 * kFrac, 56 * kFrac));
	EXPECT_EQ(0, walker(31 * kFrac, 64 * kFrac));
	EXPECT_EQ(1, walker(31 * kFrac + 1, 64 * kFrac));
	EXPECT_EQ(1, walker(48 * kFrac, 64 * kFrac));
	EXPECT_EQ(2, walker(64 * kFrac, 64 * kFrac));
	// [Doruk-Aksoy] A tall one, a Cyberdemon and a Spider Mastermind.
	EXPECT_EQ(3, walker(20 * kFrac, 80 * kFrac));
	EXPECT_EQ(3, walker(40 * kFrac, 110 * kFrac));
	EXPECT_EQ(4, walker(128 * kFrac, 100 * kFrac));
	EXPECT_EQ(-1, walker(129 * kFrac, 100 * kFrac));
	EXPECT_EQ(-1, walker(40 * kFrac, 110 * kFrac + 1));
}

TEST(SmartChaseWalkLinks, FlyersHaveASizeOfTheirOwn)
{
	EXPECT_EQ(5, ComputeSizeGroup(31 * kFrac, 56 * kFrac, true));
	EXPECT_EQ(5, ComputeSizeGroup(16 * kFrac, 56 * kFrac, true));
	EXPECT_EQ(-1, ComputeSizeGroup(32 * kFrac, 56 * kFrac, true));
	EXPECT_EQ(-1, ComputeSizeGroup(31 * kFrac, 65 * kFrac, true));
}

TEST(SmartChaseWalkLinks, AFlyerNeedsOnlyRoomBetweenFloorAndCeiling)
{
	LineFacts ledge = Open();
	ledge.ceilingFront = ledge.ceilingBack = 1024 * kFrac;
	ledge.floorBack = 900 * kFrac;
	EXPECT_TRUE(ComputeLineIsWall(ledge, 64 * kFrac, 24 * kFrac));
	EXPECT_FALSE(ComputeLineIsWall(ledge, 64 * kFrac, kAnyStep));
	ledge.floorBack = 961 * kFrac;
	EXPECT_TRUE(ComputeLineIsWall(ledge, 64 * kFrac, kAnyStep));
	// [Doruk-Aksoy] Over a middle texture as well as under it.
	LineFacts bar = Open();
	bar.bar = true;
	bar.barHigh = 64 * kFrac;
	EXPECT_FALSE(ComputeLineIsWall(bar, 64 * kFrac, kAnyStep));
	bar.barHigh = 65 * kFrac;
	EXPECT_TRUE(ComputeLineIsWall(bar, 64 * kFrac, kAnyStep));
}

TEST(SmartChaseWalkLinks, AWalkerAtAWallStandsForTheCellBeside)
{
	// [Doruk-Aksoy] The wall at 480 leaves a radius of 48 nothing from 432 to 528, all of the two cells beside it.
	const Level level(960, 960, { Units(480, 0, 480, 960) }, 48);
	auto stand = [&](int x, int y, int radius) { return ComputeStandingCell(level.grid, level.links, x * kUnit, y * kUnit, (radius + 48) * kUnit); };
	EXPECT_EQ(level.Cell(200, 400), stand(200, 400, 20));
	EXPECT_EQ(0, level.links.dirs[(size_t)level.Cell(450, 400)]);
	EXPECT_EQ(level.Cell(447, 400), stand(450, 400, 30));
	EXPECT_EQ(level.Cell(513, 400), stand(500, 400, 20));
	EXPECT_EQ(-1, stand(-40, 400, 20));
	EXPECT_EQ(-1, stand(-200, 400, 20));
}

// [Doruk-Aksoy] A player at a wall is several cells from where the widest size fits, and still never past a wall.
TEST(SmartChaseWalkLinks, AWideSizeStandsSeveralCellsFromAWall)
{
	const Level level(1920, 960, { Units(960, 0, 960, 960) }, 128);
	auto stand = [&](int x, int y, int radius) { return ComputeStandingCell(level.grid, level.links, x * kUnit, y * kUnit, (radius + 128) * kUnit); };
	for (int x = 16; x < 1920; x += 7)
	{
		for (int y = 16; y < 945; y += 31)
		{
			if (std::abs(x - 960) < 16)
				continue;
			const int cell = stand(x, y, 16);
			ASSERT_NE(-1, cell) << x << ' ' << y;
			ASSERT_NE(0, level.links.dirs[(size_t)cell]);
			ASSERT_EQ(level.Area(x < 960 ? 480 : 1440, 480), level.areas.Of(ComputePocketNode(level.grid, level.pockets, cell))) << x << ' ' << y;
		}
	}
	EXPECT_EQ(-1, stand(2300, 480, 16));
}

// [Doruk-Aksoy] A window on a level, which goes on past it, with a monster in its middle.
TEST(SmartChaseWalkLinks, PennedInByLinesRoundIt)
{
	const Grid grid = ComputeGrid(0, 0, 1920 * kUnit, 1920 * kUnit, 1 << 20);
	auto cell = [&](int x, int y) { return ComputeCellAt(grid, x * kUnit, y * kUnit); };
	Rect rect;
	auto penned = [&](const std::vector<Wall> &walls, int radius, int most) {
		Links links;
		ComputeLinks(grid, walls, {}, radius * kUnit, Whole(grid), links);
		return ComputePenned(grid, links, cell(960, 960), most, rect);
	};
	std::vector<Wall> pen = { Units(760, 760, 1160, 760), Units(1160, 760, 1160, 1160), Units(1160, 1160, 760, 1160), Units(760, 1160, 760, 760) };
	ASSERT_TRUE(penned(pen, 47, 101));
	// [Doruk-Aksoy] Its middle keeps to 153 units of the pen's, ten cells by ten.
	EXPECT_EQ(cell(810, 810), rect.j0 * grid.w + rect.i0);
	EXPECT_EQ(cell(1110, 1110), rect.j1 * grid.w + rect.i1);
	EXPECT_FALSE(penned(pen, 47, 100));
	EXPECT_FALSE(penned({}, 47, 100000));
	// [Doruk-Aksoy] A gap of 100 in one side lets this one out and not a wider one.
	pen[1] = Units(1160, 760, 1160, 1060);
	EXPECT_FALSE(penned(pen, 47, 100000));
	EXPECT_TRUE(penned(pen, 60, 100000));
}

TEST(SmartChaseWalkLinks, NearAnyEdgeOfTheGridNobodyIsPenned)
{
	const Level level(640, 640, {}, 20);
	Rect rect;
	for (const std::pair<int, int> &at : { std::make_pair(25, 320), std::make_pair(320, 25), std::make_pair(615, 320), std::make_pair(320, 615) })
		EXPECT_FALSE(ComputePenned(level.grid, level.links, level.Cell(at.first, at.second), 1 << 20, rect));
}

// [Doruk-Aksoy] The spare cells round the level are too tight for this one, and there are no neighbours past them.
TEST(SmartChaseWalkLinks, AWalkerAtTheGridsEdgeStandsForNoCell)
{
	const Level level(640, 640, {}, 40);
	EXPECT_EQ(-1, ComputeStandingCell(level.grid, level.links, level.grid.x0 + kUnit, level.grid.y0 + kUnit, kCell));
	EXPECT_EQ(-1, ComputeStandingCell(level.grid, level.links, level.grid.x0 - kUnit, level.grid.y0 + kUnit, kCell));
}

TEST(SmartChaseWalkLinks, AWalkerNeverStandsForACellAcrossAWall)
{
	// [Doruk-Aksoy] A radius of 20 stands in a passage 44 wide where 31 does not fit, beside open ground past the wall.
	for (int left = 300; left < 332; left++)
	{
		const Level level(960, 960, { Units(left, 0, left, 960), Units(left + 44, 0, left + 44, 960) }, 31);
		for (int x = left + 20; x <= left + 24; x++)
			ASSERT_EQ(-1, ComputeStandingCell(level.grid, level.links, x * kUnit, 480 * kUnit, 51 * kUnit)) << left << ' ' << x;
		ASSERT_NE(-1, ComputeStandingCell(level.grid, level.links, (left - 20) * kUnit, 480 * kUnit, 51 * kUnit)) << left;
	}
}

TEST(SmartChaseWalkLinks, ExitPoints)
{
	// [Doruk-Aksoy] A gap from 180 to 244 leaves a radius of 20 the places from 200 to 224, in the cell from 192.
	const Level level(640, 640, { Units(320, 0, 320, 180), Units(320, 244, 320, 640) }, 20);
	auto exit = [&](int x, int y, int dir) {
		int64_t ex, ey;
		ComputeExitPoint(level.grid, level.links, level.Cell(x, y), dir, x * kUnit, y * kUnit, ex, ey);
		return std::make_pair((int)(ex / kUnit), (int)(ey / kUnit));
	};
	EXPECT_EQ(std::make_pair(320, 212), exit(300, 200, 0));
	EXPECT_EQ(std::make_pair(320, 212), exit(330, 200, 4));
	EXPECT_EQ(std::make_pair(128, 105), exit(100, 105, 0));
	EXPECT_EQ(std::make_pair(100, 128), exit(100, 105, 2));
	EXPECT_EQ(std::make_pair(100, 96), exit(100, 105, 6));
	EXPECT_EQ(std::make_pair(128, 128), exit(100, 105, 1));
	EXPECT_EQ(std::make_pair(96, 96), exit(100, 105, 5));
	// [Doruk-Aksoy] A walker beside the cell crosses a whole edge at its nearer end.
	int64_t ex, ey;
	ComputeExitPoint(level.grid, level.links, level.Cell(100, 105), 0, 100 * kUnit, 300 * kUnit, ex, ey);
	EXPECT_EQ(128 * kUnit, ey);
}

TEST(SmartChaseWalkLinks, StepsTheLinksAllow)
{
	const Level level(640, 640, { Units(320, 0, 320, 320) }, 20);
	const int w = level.grid.w, open = level.Cell(100, 100);
	EXPECT_TRUE(ComputeStepLinked(level.grid, level.links, open, open));
	EXPECT_TRUE(ComputeStepLinked(level.grid, level.links, open, open + w + 1));
	EXPECT_FALSE(ComputeStepLinked(level.grid, level.links, open, open + 2));
	EXPECT_FALSE(ComputeStepLinked(level.grid, level.links, open, open - 2));
	EXPECT_FALSE(ComputeStepLinked(level.grid, level.links, open, open + 2 * w));
	EXPECT_FALSE(ComputeStepLinked(level.grid, level.links, open, open - 2 * w));
	const int beside = level.Cell(310, 100);
	EXPECT_FALSE(ComputeStepLinked(level.grid, level.links, beside, beside + 1));
	// [Doruk-Aksoy] Round the wall's end the corner itself is shut, and one of the two ways round it is open.
	Grid grid;
	grid.w = grid.h = 2;
	Links links;
	links.dirs = { 1 << 0, 1 << 2, 0, 0 };
	EXPECT_TRUE(ComputeStepLinked(grid, links, 0, 3));
	links.dirs = { 1 << 2, 0, 1 << 0, 0 };
	EXPECT_TRUE(ComputeStepLinked(grid, links, 0, 3));
	links.dirs = { 1 << 2 | 1 << 0, 0, 0, 0 };
	EXPECT_FALSE(ComputeStepLinked(grid, links, 0, 3));
}

TEST(SmartChaseWalkLinks, BoxDistances)
{
	const Wall flat = Units(0, 0, 100, 0);
	EXPECT_EQ(30 * kUnit, ComputeBoxDistance(flat, Units(0, 30, 100, 30)));
	EXPECT_EQ(50 * kUnit, ComputeBoxDistance(flat, Units(150, 20, 150, 90)));
	EXPECT_EQ(0, ComputeBoxDistance(flat, Units(50, -10, 50, 10)));
	EXPECT_EQ(0, ComputeBoxDistance(flat, Units(100, 0, 200, 50)));
	EXPECT_EQ(10 * kUnit, ComputeBoxDistance(flat, Units(50, 10, 90, 60)));
	// [Doruk-Aksoy] From (0, 60) the diagonal comes closest at (30, 30).
	EXPECT_EQ(30 * kUnit, ComputeBoxDistance(Units(0, 0, 100, 100), Units(0, 60, -50, 60)));
	EXPECT_EQ(30 * kUnit, ComputeBoxDistance(Units(100, -100, 0, 0), Units(0, -60, -50, -60)));
}

TEST(SmartChaseWalkLinks, BoxDistanceMatchesASearch)
{
	std::mt19937 rng(23);
	auto at = [&]() { return (int32_t)(rng() % 1600u); };
	for (int round = 0; round < 300; round++)
	{
		const Wall a = { at(), at(), at(), at() }, b = { at(), at(), at(), at() };
		int64_t least = INT64_MAX;
		for (int i = 0; i <= 200; i++)
			for (int j = 0; j <= 200; j++)
				least = std::min(least, std::max(std::abs(((int64_t)a.ax * (200 - i) + (int64_t)a.bx * i - (int64_t)b.ax * (200 - j) - (int64_t)b.bx * j) / 200),
					std::abs(((int64_t)a.ay * (200 - i) + (int64_t)a.by * i - (int64_t)b.ay * (200 - j) - (int64_t)b.by * j) / 200)));
		EXPECT_LE(ComputeBoxDistance(a, b), least + 2);
		EXPECT_GE(ComputeBoxDistance(a, b), least - 17);
	}
}

namespace {

// [Doruk-Aksoy] A hall with stairs across it from x = 300, each step this high and deep.
std::vector<StepLine> Stairs(int count, int rise, int depth, int from = 300)
{
	std::vector<StepLine> steps;
	for (int k = 0; k < count; k++)
		steps.push_back(StepLine{ Units(from + k * depth, 0, from + k * depth, 400), k * rise * kUnit, (k + 1) * rise * kUnit });
	return steps;
}

} // namespace

TEST(SmartChaseWalkLinks, SteepStairsStopWideWalkers)
{
	// [Doruk-Aksoy] A box 62 wide covers steps 32 deep two or three at a time: 16 high they span 32 and more, 8 high at most 24.
	const Level steep(1000, 400, {}, 31, Stairs(8, 16, 32)), gentle(1000, 400, {}, 31, Stairs(8, 8, 32)), deep(1000, 400, {}, 31, Stairs(8, 16, 64)), two(1000, 400, {}, 31, Stairs(1, 24, 32));
	EXPECT_NE(steep.Area(100, 200), steep.Area(900, 200));
	EXPECT_EQ(gentle.Area(100, 200), gentle.Area(900, 200));
	EXPECT_EQ(deep.Area(100, 200), deep.Area(900, 200));
	EXPECT_EQ(two.Area(100, 200), two.Area(900, 200));
	const Level thin(1000, 400, {}, 15, Stairs(8, 16, 32));
	EXPECT_EQ(thin.Area(100, 200), thin.Area(900, 200));
}

TEST(SmartChaseWalkLinks, AThinSharedBandNeverPassesBetweenEdges)
{
	// [Doruk-Aksoy] Two steps 48 to 61 apart share a band 1 to 14 wide, wherever it lies on the grid.
	for (int depth = 48; depth <= 63; depth++)
		for (int from = 300; from < 332; from += 3)
		{
			const Level level(1000, 400, {}, 31, Stairs(2, 16, depth, from));
			ASSERT_EQ(depth >= 62, level.Area(100, 200) == level.Area(900, 200)) << depth << " from " << from;
		}
}

TEST(SmartChaseWalkLinks, DiagonalStairsStopWideWalkersToo)
{
	for (int depth = 20; depth <= 60; depth += 8)
	{
		std::vector<StepLine> steps;
		for (int k = 0; k < 3; k++)
			steps.push_back(StepLine{ Units(100 + k * depth, 0, 500 + k * depth, 400), k * 16 * kUnit, (k + 1) * 16 * kUnit });
		const Level level(1000, 400, {}, 31, steps);
		EXPECT_NE(level.Area(50, 350), level.Area(900, 50)) << depth;
	}
}

TEST(SmartChaseWalkLinks, WhatALineSpans)
{
	int32_t low = 0, high = 0;
	LineFacts line = Open();
	EXPECT_FALSE(ComputeStep(line, false, low, high));
	EXPECT_FALSE(ComputeStep(line, true, low, high));
	line.ceilingBack = 80 * kFrac;
	EXPECT_FALSE(ComputeStep(line, false, low, high));
	EXPECT_TRUE(ComputeStep(line, true, low, high));
	EXPECT_EQ(80 * kUnit, low);
	EXPECT_EQ(0, high);
	line.floorFront = 16 * kFrac;
	line.floorBack = -8 * kFrac;
	EXPECT_TRUE(ComputeStep(line, false, low, high));
	EXPECT_EQ(-8 * kUnit, low);
	EXPECT_EQ(16 * kUnit, high);
	EXPECT_TRUE(ComputeStep(line, true, low, high));
	EXPECT_EQ(80 * kUnit, low);
	EXPECT_EQ(24 * kUnit, ComputeStepSpan(kSizeGroups[0]));
	EXPECT_EQ(-64 * kUnit, ComputeStepSpan(kSizeGroups[5]));
}

TEST(SmartChaseWalkLinks, AHighFloorAndALowCeilingStopAFlyerTogether)
{
	// [Doruk-Aksoy] The floor rises to 64 under a ceiling of 128, which this far on comes down to 100 where the floor is low again.
	for (int apart = 16; apart <= 96; apart += 16)
	{
		const std::vector<StepLine> lines = { { Units(500, 0, 500, 400), 128 * kUnit, 64 * kUnit }, { Units(500 + apart, 0, 500 + apart, 400), 100 * kUnit, 0 } };
		const Level level(1000, 400, {}, 31, lines, ComputeStepSpan(kSizeGroups[5]));
		EXPECT_EQ(apart >= 62, level.Area(100, 200) == level.Area(900, 200)) << apart;
	}
	// [Doruk-Aksoy] With 64 left between the two it fits.
	const std::vector<StepLine> room = { { Units(500, 0, 500, 400), 128 * kUnit, 36 * kUnit }, { Units(516, 0, 516, 400), 100 * kUnit, 0 } };
	const Level level(1000, 400, {}, 31, room, ComputeStepSpan(kSizeGroups[5]));
	EXPECT_EQ(level.Area(100, 200), level.Area(900, 200));
}

TEST(SmartChaseWalkLinks, MonsterUsesDoors)
{
	EXPECT_TRUE(ComputeMonsterUses(false, true, false, false));
	EXPECT_FALSE(ComputeMonsterUses(false, false, true, true));
	EXPECT_FALSE(ComputeMonsterUses(true, true, false, false));
	EXPECT_TRUE(ComputeMonsterUses(true, false, true, false));
	EXPECT_TRUE(ComputeMonsterUses(true, false, false, true));
}
