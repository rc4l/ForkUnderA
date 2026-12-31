// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/sightlines_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace zx::smartchase;

namespace {

Wall Units(int ax, int ay, int bx, int by) { return Wall{ ax * kUnit, ay * kUnit, bx * kUnit, by * kUnit }; }

struct Level
{
	Grid grid;
	Links links;

	Level(int w, int h, std::vector<Wall> walls, int radius)
	{
		grid = ComputeGrid(0, 0, w * kUnit, h * kUnit, 1 << 20);
		for (const Wall &wall : { Units(0, 0, w, 0), Units(w, 0, w, h), Units(w, h, 0, h), Units(0, h, 0, 0) })
			walls.push_back(wall);
		ComputeLinks(grid, walls, {}, radius * kUnit, Rect{ 0, 0, grid.w - 1, grid.h - 1 }, links);
	}
	int Cell(int x, int y) const { return ComputeCellAt(grid, x * kUnit, y * kUnit); }
	bool Open(int x, int y, int tox, int toy, int most = 64) const { return ComputeLineOpen(grid, links, 0, x * kUnit, y * kUnit, tox * kUnit, toy * kUnit, most); }
	bool Farthest(int x, int y, int last, unsigned dirs, int most, int64_t &ox, int64_t &oy) const
	{
		return ComputeFarthest(grid, links, Cell(x, y), x * kUnit, y * kUnit, most, last, [dirs](int) { return dirs; }, ox, oy);
	}
};

} // namespace

TEST(SmartChaseSightlines, CellMiddle)
{
	const Level level(512, 512, {}, 20);
	int64_t x, y;
	ComputeCellMiddle(level.grid, level.Cell(200, 330), x, y);
	EXPECT_EQ(ComputeCellAt(level.grid, x, y), level.Cell(200, 330));
	EXPECT_EQ((x - level.grid.x0) % kCell, kCell / 2);
	EXPECT_EQ((y - level.grid.y0) % kCell, kCell / 2);
}

TEST(SmartChaseSightlines, OpenAtAnyAngleBothWays)
{
	const Level level(1024, 1024, {}, 20);
	for (const Wall &w : { Units(100, 100, 900, 330), Units(100, 100, 300, 900), Units(100, 900, 800, 200), Units(120, 500, 900, 500), Units(500, 120, 500, 900), Units(100, 100, 900, 900), Units(400, 400, 402, 401) })
	{
		EXPECT_TRUE(ComputeLineOpen(level.grid, level.links, 0, w.ax, w.ay, w.bx, w.by, 80));
		EXPECT_TRUE(ComputeLineOpen(level.grid, level.links, 0, w.bx, w.by, w.ax, w.ay, 80));
	}
}

TEST(SmartChaseSightlines, ACornerIsCrossedAtOnce)
{
	const Level level(512, 512, {}, 20);
	int64_t x0, y0, x1, y1;
	ComputeCellMiddle(level.grid, level.Cell(200, 200), x0, y0);
	ComputeCellMiddle(level.grid, level.Cell(264, 264), x1, y1);
	// [Doruk-Aksoy] Two slant steps, not four straight ones.
	EXPECT_TRUE(ComputeLineOpen(level.grid, level.links, 0, x0, y0, x1, y1, 2));
}

TEST(SmartChaseSightlines, StopsAtWallsGapsAndLimits)
{
	const Level level(1024, 1024, { Units(512, 0, 512, 480), Units(512, 544, 512, 1024) }, 20);
	EXPECT_FALSE(level.Open(200, 200, 900, 250));
	EXPECT_TRUE(level.Open(200, 200, 400, 800));
	// [Doruk-Aksoy] Through a gap free in part only by its middle, which no line promises.
	EXPECT_FALSE(level.Open(200, 512, 900, 512));
	EXPECT_FALSE(level.Open(100, 100, 400, 100, 3));
	EXPECT_FALSE(level.Open(100, 100, 5000, 100));
	EXPECT_FALSE(level.Open(5000, 100, 100, 100));
}

TEST(SmartChaseSightlines, FarthestAlongAWay)
{
	const Level level(1024, 1024, {}, 20);
	int64_t x, y;
	ASSERT_TRUE(level.Farthest(200, 200, 8, 1u << 1, 5, x, y));
	EXPECT_EQ(ComputeCellAt(level.grid, x, y), level.Cell(360, 360));
	// [Doruk-Aksoy] Of two ways the one nearest to where it faces, on either side.
	ASSERT_TRUE(level.Farthest(200, 200, 1, 1u << 2 | 1u << 5, 4, x, y));
	EXPECT_EQ(ComputeCellAt(level.grid, x, y), level.Cell(200, 328));
	ASSERT_TRUE(level.Farthest(200, 200, 1, 1u << 0 | 1u << 5, 4, x, y));
	EXPECT_EQ(ComputeCellAt(level.grid, x, y), level.Cell(328, 200));
}

TEST(SmartChaseSightlines, OfWaysOfTheSameLengthTheOneThatGetsFarthest)
{
	// [Doruk-Aksoy] To go round the wall's lower end it may go slantwise first, up to the wall, or down first.
	const Level level(1024, 1024, { Units(640, 400, 640, 1024) }, 20);
	const int corner = level.Cell(612, 330);
	const auto dirs = [&level, corner](int cell) {
		const int dx = corner % level.grid.w - cell % level.grid.w, dy = cell / level.grid.w - corner / level.grid.w;
		return (dx > 0 && dy > 0 ? 1u << 7 : 0u) | (dy > dx && dy > 0 ? 1u << 6 : 0u) | (dx > dy && dx > 0 ? 1u : 0u);
	};
	const int from = level.Cell(410, 800);
	int64_t x = 0, y = 0, bx = 0, by = 0;
	const int first = ComputeFarthest(level.grid, level.links, from, 410 * kUnit, 800 * kUnit, 20, 7, dirs, x, y);
	const int best = ComputeFarthestOfAll(level.grid, level.links, from, 410 * kUnit, 800 * kUnit, 20, 7, dirs, bx, by);
	EXPECT_GT(best, first + 20);
	EXPECT_LT(by, y);
	EXPECT_EQ(ComputeFarthestOfAll(level.grid, level.links, corner, 612 * kUnit, 330 * kUnit, 20, 7, dirs, bx, by), 0);
}

TEST(SmartChaseSightlines, FarthestStopsWhereTheLineDoes)
{
	const Level level(1024, 1024, { Units(512, 0, 512, 1024) }, 20);
	int64_t x, y;
	ASSERT_TRUE(level.Farthest(300, 300, 0, 1u, 14, x, y));
	EXPECT_LT(x, 512 * kUnit);
	EXPECT_FALSE(level.Farthest(300, 300, 0, 0, 14, x, y));
	EXPECT_FALSE(level.Farthest(480, 300, 0, 1u, 14, x, y));
}
