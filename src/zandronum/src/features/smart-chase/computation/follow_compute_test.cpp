// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/follow_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <vector>

using namespace zx::smartchase;

namespace {

const int64_t kRaw = 1 << 16;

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
	bool Clear(int x, int y, int tox, int toy, int most = 48) const { return ComputeStraightClear(grid, links, Cell(x, y), Cell(tox, toy), most); }
};

unsigned Bits(std::initializer_list<int> dirs)
{
	unsigned set = 0;
	for (int d : dirs)
		set |= 1u << d;
	return set;
}

std::vector<int> Order(unsigned best, unsigned good, int dx, int dy, int olddir, uint32_t roll)
{
	const DirOrder order = ComputeDirOrder(best, good, dx * kRaw, dy * kRaw, olddir, roll);
	return std::vector<int>(order.dirs, order.dirs + order.count);
}

// [Doruk-Aksoy] Rolls with no longer way first, the longer axis first, and the rotation starting at a direction.
uint32_t Roll(int start) { return 1u | 1u << 8 | (uint32_t)start << 16; }

} // namespace

TEST(SmartChaseFollow, SettingAndFlags)
{
	EXPECT_FALSE(ComputeFollows(0, true, false));
	EXPECT_TRUE(ComputeFollows(1, true, false));
	EXPECT_FALSE(ComputeFollows(1, false, false));
	EXPECT_TRUE(ComputeFollows(2, false, false));
	EXPECT_FALSE(ComputeFollows(2, true, true));
	EXPECT_FALSE(ComputeFollows(-1, true, false));
}

TEST(SmartChaseFollow, LegCountsDownToALook)
{
	uint8_t route = 3;
	EXPECT_TRUE(ComputeOnLeg(route));
	EXPECT_FALSE(ComputeLegEnds(route));
	EXPECT_FALSE(ComputeLegEnds(route));
	EXPECT_TRUE(ComputeLegEnds(route));
	EXPECT_EQ(route, 1);
	EXPECT_FALSE(ComputeRouteStaysDropped(route));
	EXPECT_FALSE(ComputeOnLeg(0));
}

TEST(SmartChaseFollow, DroppedRouteCountsReplans)
{
	uint8_t route = ComputeRouteDropped(2);
	EXPECT_FALSE(ComputeOnLeg(route));
	EXPECT_TRUE(ComputeRouteStaysDropped(route));
	EXPECT_TRUE(ComputeRouteStaysDropped(route));
	EXPECT_FALSE(ComputeRouteStaysDropped(route));
	EXPECT_FALSE(ComputeOnLeg(route));
	EXPECT_EQ(ComputeRouteDropped(0), ComputeRouteDropped(1));
	EXPECT_FALSE(ComputeIsApart(ComputeRouteDropped(1000)));
}

TEST(SmartChaseFollow, ApartRouteTellsOpeningsAndPlayersApart)
{
	for (unsigned openings : { 0u, 1u, 62u, 63u, 1000000u, 4294967295u })
		for (int player : { 0, 1, 7, 63 })
		{
			uint8_t route = ComputeRouteApart(openings, player);
			EXPECT_TRUE(ComputeIsApart(route));
			EXPECT_FALSE(ComputeOnLeg(route));
			EXPECT_FALSE(ComputeRouteStaysDropped(route));
			EXPECT_EQ(route, ComputeRouteApart(openings, player));
			if (openings + 1 != 0)
				EXPECT_NE(route, ComputeRouteApart(openings + 1, player));
			EXPECT_NE(route, ComputeRouteApart(openings, player + 1));
		}
}

TEST(SmartChaseFollow, AnAreaIsNewOnlyWhenNotSeenLately)
{
	SeenAreas seen;
	EXPECT_TRUE(seen.Enter(7, 100, 50));
	EXPECT_FALSE(seen.Enter(7, 108, 50));
	EXPECT_TRUE(seen.Enter(9, 116, 50));
	EXPECT_FALSE(seen.Enter(7, 124, 50));
	EXPECT_FALSE(seen.Enter(9, 166, 50));
	EXPECT_TRUE(seen.Enter(7, 175, 50));
	// [Doruk-Aksoy] The longest unseen makes room: 7, 9 and the next two fill it, so a fifth takes 9's place.
	EXPECT_TRUE(seen.Enter(1, 176, 50));
	EXPECT_TRUE(seen.Enter(2, 177, 50));
	EXPECT_TRUE(seen.Enter(3, 178, 50));
	EXPECT_FALSE(seen.Enter(7, 179, 50));
	EXPECT_TRUE(seen.Enter(9, 180, 50));
	// [Doruk-Aksoy] A clock that went back, as in another game, counts as new.
	EXPECT_TRUE(seen.Enter(7, 20, 50));
}

TEST(SmartChaseFollow, StraightClear)
{
	const Level level(960, 960, { Units(480, 0, 480, 640) }, 20);
	EXPECT_TRUE(level.Clear(100, 100, 400, 700));
	EXPECT_TRUE(level.Clear(400, 700, 100, 100));
	EXPECT_TRUE(level.Clear(100, 100, 100, 100));
	EXPECT_FALSE(level.Clear(100, 100, 800, 100));
	EXPECT_FALSE(level.Clear(100, 100, 100, 800, 10));
	EXPECT_TRUE(level.Clear(100, 800, 800, 800));
}

TEST(SmartChaseFollow, NarrowGapIsNoClearWay)
{
	// [Doruk-Aksoy] A 64-wide gap off the grid, which a radius of 31 crosses only in part of an edge.
	const Level level(960, 960, { Units(480, 0, 480, 410), Units(480, 474, 480, 960) }, 31);
	const int west = level.Cell(470, 442);
	EXPECT_TRUE(level.links.dirs[(size_t)west] & 1);
	EXPECT_FALSE(ComputeStraightClear(level.grid, level.links, west, west + 1, 48));
}

TEST(SmartChaseFollow, OrderKeepsTodaysPicksTheMapAgreesWith)
{
	// [Doruk-Aksoy] In the open: slantwise, then the longer axis, then the other.
	EXPECT_EQ(Order(Bits({ 0, 1, 2 }), 0, 500, 200, 8, Roll(0)), (std::vector<int>{ 1, 0, 2 }));
	EXPECT_EQ(Order(Bits({ 0, 1, 2 }), 0, 200, 500, 8, Roll(0)), (std::vector<int>{ 1, 2, 0 }));
	// [Doruk-Aksoy] Now and then the shorter axis goes first.
	EXPECT_EQ(Order(Bits({ 0, 1, 2 }), 0, 500, 200, 8, 1u), (std::vector<int>{ 1, 2, 0 }));
	EXPECT_EQ(Order(Bits({ 3, 4, 5, 6, 7 }), 0, -500, 200, 8, Roll(6)), (std::vector<int>{ 3, 4, 6, 7, 5 }));
	EXPECT_EQ(Order(Bits({ 5 }), 0, -500, -200, 8, Roll(0)), (std::vector<int>{ 5 }));
	EXPECT_EQ(Order(Bits({ 7 }), 0, 500, -200, 8, Roll(0)), (std::vector<int>{ 7 }));
	// [Doruk-Aksoy] Within 10 units of an axis there is no slant.
	EXPECT_EQ(Order(Bits({ 0, 1 }), 0, 500, 5, 8, Roll(0)), (std::vector<int>{ 0, 1 }));
	EXPECT_EQ(Order(Bits({ 1, 2 }), 0, 5, 500, 8, Roll(0)), (std::vector<int>{ 2, 1 }));
}

TEST(SmartChaseFollow, OrderFollowsTheMapRoundAWall)
{
	// [Doruk-Aksoy] The target is east, the way is north or north-west.
	EXPECT_EQ(Order(Bits({ 2, 3 }), Bits({ 1, 2, 3 }), 500, 0, 8, Roll(3)), (std::vector<int>{ 3, 2, 1 }));
	EXPECT_EQ(Order(Bits({ 2, 3 }), Bits({ 1, 2, 3 }), 500, 0, 8, Roll(2)), (std::vector<int>{ 2, 3, 1 }));
	// [Doruk-Aksoy] One time in four today's pick may be a slightly longer way.
	EXPECT_EQ(Order(Bits({ 2 }), Bits({ 1, 2 }), 500, 300, 8, Roll(2)), (std::vector<int>{ 2, 1 }));
	EXPECT_EQ(Order(Bits({ 2 }), Bits({ 1, 2 }), 500, 300, 8, Roll(2) & ~3u), (std::vector<int>{ 1, 2 }));
	// [Doruk-Aksoy] Turning right round comes last, but comes.
	EXPECT_EQ(Order(Bits({ 2, 3 }), 0, 500, 0, 6, Roll(2)), (std::vector<int>{ 3, 2 }));
	EXPECT_EQ(Order(Bits({ 2 }), 0, 500, 0, 6, Roll(2)), (std::vector<int>{ 2 }));
	EXPECT_TRUE(Order(0, 0, 500, 0, 6, Roll(2)).empty());
}

TEST(SmartChaseFollow, RunEndsWhereTheMapTurns)
{
	const Level level(960, 960, {}, 20);
	const int cell = level.Cell(100, 500);
	const int64_t x = 100 * kUnit, y = 500 * kUnit;
	auto run = [&](std::vector<int> dists, int most) {
		return ComputeRun(level.grid, level.links, cell, 0, x, y, most, [&](int c) { return dists[(size_t)(c - cell)]; });
	};
	EXPECT_EQ(run({ 50, 45, 40, 35, 40, 45 }, 9), 3);
	EXPECT_EQ(run({ 50, 45, 40, 35, 30, 25 }, 2), 2);
	EXPECT_EQ(run({ 50, 50, 40, 40, 40, 30 }, 9), 3);
	EXPECT_EQ(run({ 50, 65535 }, 9), 0);
	// [Doruk-Aksoy] And at a wall.
	EXPECT_EQ(ComputeRun(level.grid, level.links, level.Cell(800, 500), 0, 800 * kUnit, y, 99, [&](int c) { return 99999 - c; }), level.Cell(930, 500) - level.Cell(800, 500));
}

TEST(SmartChaseFollow, RunsOnOnlyLinedUpWithAGap)
{
	const Level level(960, 960, { Units(480, 0, 480, 410), Units(480, 474, 480, 960), Units(0, 700, 230, 700), Units(294, 700, 480, 700) }, 31);
	const int west = level.Cell(470, 442);
	EXPECT_TRUE(ComputeRunsOn(level.grid, level.links, west, 0, 470 * kUnit, 442 * kUnit));
	EXPECT_FALSE(ComputeRunsOn(level.grid, level.links, west, 0, 470 * kUnit, 439 * kUnit));
	const int south = level.Cell(262, 690);
	EXPECT_TRUE(ComputeRunsOn(level.grid, level.links, south, 2, 262 * kUnit, 690 * kUnit));
	EXPECT_FALSE(ComputeRunsOn(level.grid, level.links, south, 2, 265 * kUnit, 690 * kUnit));
	EXPECT_FALSE(ComputeRunsOn(level.grid, level.links, level.Cell(470, 300), 0, 470 * kUnit, 300 * kUnit));
	EXPECT_TRUE(ComputeRunsOn(level.grid, level.links, level.Cell(200, 200), 1, 200 * kUnit, 200 * kUnit));
}

TEST(SmartChaseFollow, LegEndsInsideTheCellItLeadsTo)
{
	const Level level(960, 960, {}, 20);
	const int x = 507, y = 490;
	const int cell = level.Cell(x, y);
	const double slant = std::sqrt(0.5);
	for (int d = 0; d < 8; d++)
	{
		for (int run = 1; run < 7; run++)
		{
			for (int speed : { 3, 8, 10, 20 })
			{
				const int calls = ComputeLegCalls(level.grid, cell, d, run, x * kUnit, y * kUnit, speed * kUnit);
				auto at = [&](int n) {
					const double far = n * speed * ((d & 1) ? slant : 1.0);
					return ComputeCellAt(level.grid, (int64_t)std::floor((x + kDirX[d] * far) * kUnit), (int64_t)std::floor((y + kDirY[d] * far) * kUnit));
				};
				auto cells = [&](int c) {
					const int dx = std::abs(c % level.grid.w - cell % level.grid.w), dy = std::abs(c / level.grid.w - cell / level.grid.w);
					return kDirX[d] == 0 ? dy : kDirY[d] == 0 ? dx : std::min(dx, dy);
				};
				EXPECT_GE(cells(at(calls)), run) << d << " " << run << " " << speed;
				EXPECT_LE(cells(at(calls - 1)), run) << d << " " << run << " " << speed;
			}
		}
	}
	EXPECT_EQ(ComputeLegCalls(level.grid, cell, 0, 0, x * kUnit, y * kUnit, 8 * kUnit), 1);
	EXPECT_EQ(ComputeLegCalls(level.grid, cell, 0, 3, x * kUnit, y * kUnit, 0), 1);
	EXPECT_EQ(ComputeLegCalls(level.grid, cell, 0, 10, x * kUnit, y * kUnit, 1), kLegMost);
	EXPECT_EQ(ComputeLegCalls(level.grid, cell, 1, 10, x * kUnit, y * kUnit, 1), kLegMost);
}

TEST(SmartChaseFollow, StepTowardIsNeverLongerThanSpeed)
{
	int64_t sx, sy;
	ComputeStepToward(3 * kRaw, -4 * kRaw, 8 * kRaw, sx, sy);
	EXPECT_EQ(sx, 3 * kRaw);
	EXPECT_EQ(sy, -4 * kRaw);
	ComputeStepToward(8 * kRaw, 0, 8 * kRaw, sx, sy);
	EXPECT_EQ(sx, 8 * kRaw);
	for (int k = 0; k < 64; k++)
	{
		const double turn = k * 0.0981747704;
		const int64_t dx = (int64_t)(std::cos(turn) * 100 * kRaw), dy = (int64_t)(std::sin(turn) * 100 * kRaw);
		ComputeStepToward(dx, dy, 8 * kRaw, sx, sy);
		const double length = std::sqrt((double)sx * sx + (double)sy * sy);
		EXPECT_LE(length, 8.0 * kRaw);
		EXPECT_GT(length, 7.99 * kRaw);
		EXPECT_GE((double)sx * dx + (double)sy * dy, 0.9999 * length * std::sqrt((double)dx * dx + (double)dy * dy));
	}
}
