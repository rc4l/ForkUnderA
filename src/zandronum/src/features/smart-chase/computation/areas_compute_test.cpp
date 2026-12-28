// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/areas_compute.h"
#include "features/smart-chase/computation/stories_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <vector>

using namespace zx::smartchase;

namespace {

Wall Units(int ax, int ay, int bx, int by) { return Wall{ ax * kUnit, ay * kUnit, bx * kUnit, by * kUnit }; }

// [Doruk-Aksoy] A room 1280 by 640 with walls that come and go.
struct Moving
{
	Grid grid;
	std::vector<Wall> outline, walls;
	Links links;
	Pockets pockets;
	Areas areas;

	explicit Moving(const std::vector<Wall> &inner) : outline({ Units(0, 0, 1280, 0), Units(1280, 0, 1280, 640), Units(1280, 640, 0, 640), Units(0, 640, 0, 0) }), walls(inner)
	{
		grid = ComputeGrid(0, 0, 1280 * kUnit, 640 * kUnit, 1 << 20);
		Read(Rect{ 0, 0, grid.w - 1, grid.h - 1 });
		areas.Build(Graph());
	}
	PocketGraph Graph() const { return PocketGraph(grid, pockets); }
	bool Read(const Rect &rect)
	{
		std::vector<Wall> all = outline;
		all.insert(all.end(), walls.begin(), walls.end());
		ComputeLinks(grid, all, {}, 20 * kUnit, rect, links);
		return ComputePockets(grid, links, rect, pockets);
	}
	// [Doruk-Aksoy] Puts another wall in one's place and reads what is round both again.
	bool Move(size_t which, const Wall &to)
	{
		const Wall from = walls[which];
		walls[which] = to;
		const int64_t reach = 20 * kUnit + kCell;
		Rect rect;
		EXPECT_TRUE(ComputeCellRect(grid, std::min({ from.ax, from.bx, to.ax, to.bx }) - reach, std::min({ from.ay, from.by, to.ay, to.by }) - reach,
			std::max({ from.ax, from.bx, to.ax, to.bx }) + reach, std::max({ from.ay, from.by, to.ay, to.by }) + reach, rect));
		const bool changed = Read(rect);
		if (changed)
			areas.Reread(Graph(), rect, 0);
		return changed;
	}
	int Area(int x, int y) const { return areas.Of(ComputePocketNode(grid, pockets, ComputeCellAt(grid, x * kUnit, y * kUnit))); }
	void Settle()
	{
		int all = 1 << 30;
		while (!areas.Settled())
			areas.Run(Graph(), all);
	}
	// [Doruk-Aksoy] Whether every link lies within one area, and with exactly whether every area is linked throughout.
	bool Holds(bool exactly) const
	{
		Areas whole;
		whole.Build(Graph());
		return whole.Within(areas) && (!exactly || areas.Within(whole));
	}
};

const Wall kDoorShut = Units(640, 280, 640, 360), kDoorOpen = Units(40, 40, 40, 41);
std::vector<Wall> TwoRooms(const Wall &door) { return { Units(640, 0, 640, 280), Units(640, 360, 640, 640), door }; }

} // namespace

TEST(SmartChaseAreas, ArePlacesLinkedToOneAnother)
{
	Moving level(TwoRooms(kDoorShut));
	EXPECT_EQ(level.Area(100, 100), level.Area(300, 500));
	EXPECT_NE(level.Area(100, 100), level.Area(1000, 100));
	EXPECT_NE(level.Area(100, 100), level.areas.Of(ComputePocketNode(level.grid, level.pockets, 0)));
	EXPECT_NE(0, level.Area(100, 100));
	// [Doruk-Aksoy] Two rooms and the ground round the outside.
	EXPECT_EQ(3, level.areas.Build(level.Graph()));
	EXPECT_TRUE(level.areas.Settled());
}

TEST(SmartChaseAreas, AWayThatOpensCountsAtOnceAndOneThatShutsAfterANumbering)
{
	Moving level(TwoRooms(kDoorShut));
	const int built = level.areas.Numbering();
	const unsigned apart = level.areas.Joined();
	ASSERT_TRUE(level.Move(2, kDoorOpen));
	EXPECT_NE(apart, level.areas.Joined());
	EXPECT_EQ(level.Area(100, 100), level.Area(1000, 100));
	EXPECT_FALSE(level.areas.Settled());
	const int joined = level.areas.Numbering();
	EXPECT_LT(built, joined);
	level.Settle();
	EXPECT_LT(joined, level.areas.Numbering());
	EXPECT_EQ(level.Area(100, 100), level.Area(1000, 100));
	ASSERT_TRUE(level.Move(2, kDoorShut));
	EXPECT_EQ(level.Area(100, 100), level.Area(1000, 100));
	level.Settle();
	EXPECT_NE(level.Area(100, 100), level.Area(1000, 100));
	// [Doruk-Aksoy] A wall read again where it stands asks for nothing.
	const unsigned shut = level.areas.Joined();
	EXPECT_FALSE(level.Move(2, kDoorShut));
	EXPECT_TRUE(level.areas.Settled());
	EXPECT_EQ(shut, level.areas.Joined());
}

TEST(SmartChaseAreas, ANumberingTakesNoMoreThanItsBudget)
{
	Moving level(TwoRooms(kDoorOpen));
	int budget = 100;
	level.areas.Run(level.Graph(), budget);
	EXPECT_EQ(100, budget);
	ASSERT_TRUE(level.Move(2, kDoorShut));
	budget = 0;
	level.areas.Run(level.Graph(), budget);
	EXPECT_FALSE(level.areas.Settled());
	int tics = 0;
	for (; !level.areas.Settled(); tics++)
	{
		ASSERT_LT(tics, 1000);
		// [Doruk-Aksoy] The old numbers serve until the new ones are whole.
		EXPECT_EQ(level.Area(100, 100), level.Area(1000, 100));
		budget = 10;
		level.areas.Run(level.Graph(), budget);
		EXPECT_GE(budget, 0);
	}
	EXPECT_GT(tics, 10);
	EXPECT_NE(level.Area(100, 100), level.Area(1000, 100));
}

// [Doruk-Aksoy] Whatever moves while a numbering is under way, no two linked places ever count as apart, and once all is still the areas are exact.
TEST(SmartChaseAreas, NeverPartsWhatIsLinked)
{
	int apart = 0;
	for (unsigned seed = 0; seed < 12; seed++)
	{
		std::mt19937 rng(seed);
		auto wall = [&] {
			const int x = 200 + (int)(rng() % 881), y = 200 + (int)(rng() % 241);
			return (rng() & 1) ? Units(x, y - 180, x, y + 180) : Units(x - 180, y, x + 180, y);
		};
		std::vector<Wall> inner;
		for (int k = 0; k < 12; k++)
			inner.push_back(wall());
		Moving level(inner);
		for (int step = 0; step < 40; step++)
		{
			level.Move(rng() % inner.size(), wall());
			ASSERT_TRUE(level.Holds(false)) << seed << " " << step;
			int budget = (int)(rng() % 400);
			level.areas.Run(level.Graph(), budget);
			ASSERT_TRUE(level.Holds(false)) << seed << " " << step;
			apart += !level.Holds(true);
		}
		level.Settle();
		EXPECT_TRUE(level.Holds(true)) << seed;
	}
	EXPECT_GT(apart, 0);
}

// [Doruk-Aksoy] A bridge's layer is joined where both show the same bank, also by a reading of that layer alone.
TEST(SmartChaseAreas, ReachOverLayers)
{
	Grid grid = ComputeGrid(0, 0, 640 * kUnit, 320 * kUnit, 1 << 20);
	const int per = grid.PerLayer();
	std::vector<int> sectorOf((size_t)per, 0);
	std::vector<std::vector<uint8_t> > differs(1, std::vector<uint8_t>((size_t)per, 0));
	for (int c = 0; c < per; c++)
		if (c % grid.w > 10)
			sectorOf[(size_t)c] = differs[0][(size_t)c] = 1;
	ComputeLayeredGrid(sectorOf, { { 0, 0 }, { 0, 1 } }, differs, grid);
	const Rect whole = { 0, 0, grid.w - 1, grid.h - 1 };
	const Wall across = Units(320, -128, 320, 512);
	Links links;
	Pockets pockets;
	Areas areas;
	for (int layer = 0; layer < 2; layer++)
		ComputeLinks(grid, { across }, {}, 20 * kUnit, whole, links, layer);
	for (int layer = 0; layer < 2; layer++)
		ComputePockets(grid, links, whole, pockets, layer);
	areas.Build(PocketGraph(grid, pockets));
	auto area = [&](int x, int layer) { return areas.Of(ComputePocketNode(grid, pockets, ComputeCellAt(grid, x * kUnit, 160 * kUnit) + layer * per)); };
	EXPECT_NE(area(100, 0), area(500, 1));
	ComputeLinks(grid, {}, {}, 20 * kUnit, whole, links, 1);
	ASSERT_TRUE(ComputePockets(grid, links, whole, pockets, 1));
	areas.Reread(PocketGraph(grid, pockets), whole, 1);
	EXPECT_EQ(area(100, 0), area(500, 1));
	EXPECT_NE(area(100, 0), area(500, 0));
}

TEST(SmartChaseAreas, WithinTellsAParting)
{
	const Moving open(TwoRooms(kDoorOpen)), shut(TwoRooms(kDoorShut));
	EXPECT_FALSE(open.areas.Within(shut.areas));
	EXPECT_TRUE(shut.areas.Within(shut.areas));
}
