// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/linegrid_compute.h"

#include <cmath>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::leveledit;

namespace {

const GridShape kTenByTen = { 0, 0, 10, 10, 10 };

std::vector<int> Cells(double ax, double ay, double bx, double by)
{
	return ComputeCellsOf(Segment{ { ax, ay }, { bx, by } }, kTenByTen, 0.5);
}

} // namespace

TEST(LineGrid, BoxesHoldAndMeet)
{
	Box box = ComputeBoxOf(Segment{ { 5, 1 }, { 2, 8 } });
	EXPECT_EQ(box.left, 2);
	EXPECT_EQ(box.right, 5);
	EXPECT_EQ(box.low, 1);
	EXPECT_EQ(box.high, 8);
	ComputeWiden(box, Point{ 9, -3 });
	EXPECT_EQ(box.right, 9);
	EXPECT_EQ(box.low, -3);
	EXPECT_TRUE(ComputeBoxesMeet(box, Box{ 10, 12, 0, 1 }, 1));
	EXPECT_FALSE(ComputeBoxesMeet(box, Box{ 10, 12, 0, 1 }, 0.5));
	EXPECT_FALSE(ComputeBoxesMeet(Box{ 10, 12, 0, 1 }, box, 0.5));
	EXPECT_FALSE(ComputeBoxesMeet(box, Box{ 3, 4, 20, 30 }, 1));
	EXPECT_FALSE(ComputeBoxesMeet(Box{ 3, 4, 20, 30 }, box, 1));
}

TEST(LineGrid, ALineIsInTheCellsItPasses)
{
	EXPECT_EQ(Cells(12, 15, 38, 15), (std::vector<int>{ 11, 12, 13 }));
	EXPECT_EQ(Cells(15, 38, 15, 12), (std::vector<int>{ 11, 21, 31 }));
	EXPECT_EQ(Cells(15, 15, 15, 15), (std::vector<int>{ 11 }));
	EXPECT_EQ(Cells(11, 11, 28, 28), (std::vector<int>{ 11, 12, 21, 22 }));
	// [Doruk-Aksoy] What is past the grid's edge counts in the cells along it.
	EXPECT_EQ(Cells(-50, 5, -40, 5), (std::vector<int>{ 0 }));
	EXPECT_EQ(Cells(95, 500, 95, 400), (std::vector<int>{ 99 }));
}

TEST(LineGrid, NoCellALineCrossesIsMissed)
{
	for (int turn = 0; turn < 180; turn += 7)
	{
		const double angle = turn * 3.14159265358979323846 / 180;
		const Segment s = { { 50 - 41 * std::cos(angle), 50 - 41 * std::sin(angle) }, { 50 + 41 * std::cos(angle), 50 + 41 * std::sin(angle) } };
		std::vector<bool> has(100);
		for (int cell : ComputeCellsOf(s, kTenByTen, 0.5))
		{
			EXPECT_FALSE(has[cell]);
			has[cell] = true;
		}
		for (int i = 0; i <= 1000; i++)
		{
			const double x = s.a.x + (s.b.x - s.a.x) * i / 1000, y = s.a.y + (s.b.y - s.a.y) * i / 1000;
			EXPECT_TRUE(has[int(y / 10) * 10 + int(x / 10)]) << turn;
		}
	}
}

TEST(LineGrid, AGridOverABoxHasNoMoreCellsThanAsked)
{
	const GridShape small = ComputeGridOver(Box{ -100, 100, 0, 50 }, 64, 256);
	EXPECT_EQ(small.x, -100);
	EXPECT_EQ(small.size, 64);
	EXPECT_EQ(small.cols, 4);
	EXPECT_EQ(small.rows, 1);
	const GridShape large = ComputeGridOver(Box{ 0, 10000, 0, 0 }, 64, 10);
	EXPECT_EQ(large.size, 1000);
	EXPECT_EQ(large.cols, 10);
	EXPECT_EQ(large.rows, 1);
}

TEST(LineGrid, FindsLinesNearABoxOnceAndInOrder)
{
	LineGrid grid;
	grid.Start(kTenByTen);
	const Segment across = { { 5, 55 }, { 95, 55 } }, up = { { 25, 5 }, { 25, 95 } };
	grid.Put(3, across);
	grid.Put(1, up);
	EXPECT_EQ(grid.Near(Box{ 0, 100, 0, 100 }), (std::vector<int>{ 1, 3 }));
	EXPECT_EQ(grid.Near(Box{ 80, 85, 51, 52 }), (std::vector<int>{ 3 }));
	EXPECT_TRUE(grid.Near(Box{ 80, 85, 11, 12 }).empty());
	EXPECT_EQ(grid.Cell(2, 5), (std::vector<int>{ 3, 1 }));
	EXPECT_EQ(grid.Column(25), 2);
	EXPECT_EQ(grid.Row(-7), 0);
	EXPECT_EQ(grid.Shape().cols, 10);
	grid.Take(3, across);
	EXPECT_EQ(grid.Near(Box{ 0, 100, 0, 100 }), (std::vector<int>{ 1 }));
}
