// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "features/fixed64/computation/blockwalk_compute.h"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

using namespace zx;

namespace
{

constexpr int64_t U(double units) { return int64_t(units * 65536.0); }

// [Doruk-Aksoy] The blocks FPathTraverse's loop looks in, in order, its corner case's two neighbours included.
std::vector<std::pair<int, int>> Visit(BlockWalk w)
{
	std::vector<std::pair<int, int>> out;
	for (int count = 0; count < 100; count++)
	{
		out.push_back({ w.mapx, w.mapy });
		if (w.mapx == w.endx && w.mapy == w.endy) break;
		const bool row = (w.xintercept >> 16) == w.mapx, column = (w.yintercept >> 16) == w.mapy;
		if (!row && !column) break;
		if (row && column)
		{
			out.push_back({ w.mapx + w.stepx, w.mapy });
			out.push_back({ w.mapx, w.mapy + w.stepy });
		}
		const int stepx = column ? w.stepx : 0, stepy = row ? w.stepy : 0;
		if (row) w.xintercept += w.xstep;
		if (column) w.yintercept += w.ystep;
		w.mapx += stepx;
		w.mapy += stepy;
	}
	return out;
}

bool Reaches(const BlockWalk &w)
{
	const std::vector<std::pair<int, int>> seen = Visit(w);
	return !seen.empty() && seen.back() == std::make_pair(w.endx, w.endy);
}

} // namespace

// [Doruk-Aksoy] NT2F MAP33: a shot toward the north edge of a 32768-unit map from (-1065, 11828), its end over 32768 units from the blockmap's origin, found no wall in any block but its own.
TEST(BlockWalk, AShotEndingPastThe32BitSpanStillWalksItsBlocks)
{
	const double x = -1065 + 16384, y = 11828 + 16384, reach = 8192;
	for (int deg = 5; deg < 180; deg += 10)
	{
		const double a = deg * 3.14159265358979 / 180;
		const BlockWalk w = ComputeBlockWalk(U(x), U(y), U(x + reach * std::cos(a)), U(y + reach * std::sin(a)));
		EXPECT_TRUE(Reaches(w)) << deg;
	}
}

// [Doruk-Aksoy] A walk moved by whole blocks is the same walk, wherever the blockmap's origin is.
TEST(BlockWalk, AWalkIsTheSameHoweverFarFromTheOrigin)
{
	const int blocks = 200;
	const int64_t by = U(blocks * 128);
	const double ends[][2] = { { 8000, 3000 }, { -7000, 4000 }, { -900, -8000 }, { 6000, -100 }, { 5000, 5000 }, { 0, 7000 }, { 7000, 0 } };
	for (const auto &e : ends)
	{
		const BlockWalk nearby = ComputeBlockWalk(U(8300), U(8400), U(8300 + e[0]), U(8400 + e[1]));
		const BlockWalk far = ComputeBlockWalk(U(8300) + by, U(8400) + by, U(8300 + e[0]) + by, U(8400 + e[1]) + by);
		EXPECT_EQ(nearby.xstep, far.xstep);
		EXPECT_EQ(nearby.ystep, far.ystep);
		EXPECT_EQ(nearby.xintercept + int64_t(blocks) * 65536, far.xintercept);
		EXPECT_EQ(nearby.yintercept + int64_t(blocks) * 65536, far.yintercept);
		EXPECT_EQ(Visit(nearby).size(), Visit(far).size());
		EXPECT_TRUE(Reaches(far));
	}
}

// [Doruk-Aksoy] Inside one block nothing steps, and along one axis only that axis does.
TEST(BlockWalk, StepsOnlyTheAxesThatCrossABlock)
{
	const BlockWalk still = ComputeBlockWalk(U(10), U(20), U(100), U(90));
	EXPECT_EQ(still.stepx, 0);
	EXPECT_EQ(still.stepy, 0);
	EXPECT_EQ(Visit(still).size(), 1u);
	const BlockWalk west = ComputeBlockWalk(U(1000), U(20), U(100), U(20));
	EXPECT_EQ(west.stepx, -1);
	EXPECT_EQ(west.stepy, 0);
	EXPECT_EQ(Visit(west).size(), 8u);
}

// [Doruk-Aksoy] [RH]'s case: a diagonal through the blocks' corners starts from its own block's corner, both ways, and one off them does not.
TEST(BlockWalk, ADiagonalThroughCornersStartsAtItsBlock)
{
	const BlockWalk up = ComputeBlockWalk(U(192), U(192), U(704), U(704));
	EXPECT_EQ(up.xintercept, 65536);
	EXPECT_EQ(up.yintercept, 65536);
	EXPECT_TRUE(Reaches(up));
	const BlockWalk down = ComputeBlockWalk(U(704), U(704), U(192), U(192));
	EXPECT_EQ(down.xintercept, 5 * 65536);
	EXPECT_EQ(down.yintercept, 5 * 65536);
	EXPECT_TRUE(Reaches(down));
	const BlockWalk off = ComputeBlockWalk(U(192), U(200), U(704), U(712));
	EXPECT_NE(off.xintercept, 65536);
	EXPECT_TRUE(Reaches(off));
}
