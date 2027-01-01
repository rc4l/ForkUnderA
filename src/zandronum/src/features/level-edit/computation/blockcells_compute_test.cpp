// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/blockcells_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::leveledit;

namespace {

const BlockShape kShape = { -512, -512, 8, 8 };

// [Doruk-Aksoy] A two by one blockmap whose cells hold lines 0 and 1, and 2.
BlockLump Lump()
{
	const std::vector<int> made = { 0, 0, 2, 1, 6, 10, 0, 0, 1, -1, 0, 2, -1 };
	BlockLump lump = { new int[made.size()], int(made.size()), int(made.size()), {} };
	std::copy(made.begin(), made.end(), lump.data);
	return lump;
}

std::vector<int> ListOf(const BlockLump &lump, int cell)
{
	const int *at = lump.data + lump.data[4 + cell];
	EXPECT_EQ(*at++, 0);
	std::vector<int> lines;
	while (*at != -1)
		lines.push_back(*at++);
	return lines;
}

} // namespace

TEST(BlockCells, AShapeHoldsWhatIsOverIt)
{
	EXPECT_TRUE(kShape.Holds(-512, -512));
	EXPECT_TRUE(kShape.Holds(511, 511));
	EXPECT_FALSE(kShape.Holds(512, 0));
	EXPECT_FALSE(kShape.Holds(0, 512));
	EXPECT_FALSE(kShape.Holds(-513, 0));
	EXPECT_FALSE(kShape.Holds(0, -513));
}

TEST(BlockCells, StraightLines)
{
	EXPECT_EQ(ComputeBlockCells(-500, -500, -200, -500, kShape), (std::vector<int>{ 0, 1, 2 }));
	EXPECT_EQ(ComputeBlockCells(-200, -500, -500, -500, kShape), (std::vector<int>{ 0, 1, 2 }));
	EXPECT_EQ(ComputeBlockCells(-500, -200, -500, -500, kShape), (std::vector<int>{ 0, 8, 16 }));
	EXPECT_EQ(ComputeBlockCells(-500, -500, -490, -480, kShape), (std::vector<int>{ 0 }));
}

TEST(BlockCells, AnExactDiagonalPassesTheCornersItsWay)
{
	EXPECT_EQ(ComputeBlockCells(-512, -512, -384, -384, kShape).front(), 0);
	EXPECT_EQ(ComputeBlockCells(-512, -512, -384, -384, kShape).back(), 9);
	// [Doruk-Aksoy] Nearer the top edge than the right one it leaves upwards, and the other way round.
	EXPECT_EQ(ComputeBlockCells(-500, -450, -300, -250, kShape), (std::vector<int>{ 0, 8, 9, 17 }));
	EXPECT_EQ(ComputeBlockCells(-450, -500, -250, -300, kShape), (std::vector<int>{ 0, 1, 9, 10 }));
	EXPECT_EQ(ComputeBlockCells(-300, -250, -500, -450, kShape).back(), 0);
	EXPECT_EQ(ComputeBlockCells(-250, -300, -450, -500, kShape).back(), 0);
}

TEST(BlockCells, NoCellALineCrossesIsMissed)
{
	for (int turn = 0; turn < 360; turn += 5)
	{
		const double angle = turn * 3.14159265358979323846 / 180;
		const int x1 = 37, y1 = -21, x2 = int(x1 + 440 * std::cos(angle)), y2 = int(y1 + 440 * std::sin(angle));
		const std::vector<int> cells = ComputeBlockCells(x1, y1, x2, y2, kShape);
		for (size_t i = 1; i < cells.size(); i++)
		{
			const int across = std::abs(cells[i] % 8 - cells[i - 1] % 8), up = std::abs(cells[i] / 8 - cells[i - 1] / 8);
			EXPECT_LE(across + up, 1) << turn;
		}
		for (int i = 0; i <= 400; i++)
		{
			const double x = x1 + (x2 - x1) * i / 400.0 + 512, y = y1 + (y2 - y1) * i / 400.0 + 512;
			const double inX = std::fmod(x, 128), inY = std::fmod(y, 128);
			if (inX < 2 || inX > 126 || inY < 2 || inY > 126)
				continue;
			EXPECT_NE(std::find(cells.begin(), cells.end(), int(y / 128) * 8 + int(x / 128)), cells.end()) << turn;
		}
	}
}

TEST(BlockCells, LinesGoWhereTheyAreAndNowhereElse)
{
	BlockLump lump = Lump();
	EXPECT_EQ(ComputeBlockLumpSize(lump.data), 13);
	// [Doruk-Aksoy] Line 1 goes over to the other cell, which gets a larger list in a larger lump.
	ComputePatchedBlocks(lump, { BlockMove{ 1, { 1 } } }, { 0, 1 });
	EXPECT_EQ(ListOf(lump, 0), (std::vector<int>{ 0 }));
	EXPECT_EQ(ListOf(lump, 1), (std::vector<int>{ 1, 2 }));
	EXPECT_EQ(lump.data[2], 2);
	EXPECT_GT(lump.size, 13);
	// [Doruk-Aksoy] A line that stays in a cell leaves its list as it is, and one added fits the room it has.
	const int used = lump.used;
	ComputePatchedBlocks(lump, { BlockMove{ 1, { 1 } }, BlockMove{ 3, { 1 } } }, { 1 });
	EXPECT_EQ(ListOf(lump, 1), (std::vector<int>{ 1, 2, 3 }));
	EXPECT_EQ(lump.used, used);
	ComputePatchedBlocks(lump, { BlockMove{ 1, { 1 } } }, { 1 });
	EXPECT_EQ(ListOf(lump, 1), (std::vector<int>{ 1, 2, 3 }));
	// [Doruk-Aksoy] One that is nowhere now is out of both.
	ComputePatchedBlocks(lump, { BlockMove{ 2, {} } }, { 0, 1 });
	EXPECT_EQ(ListOf(lump, 1), (std::vector<int>{ 1, 3 }));
	delete[] lump.data;
}
