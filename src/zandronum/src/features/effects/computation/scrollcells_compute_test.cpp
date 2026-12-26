// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/effects/computation/scrollcells_compute.h"

#include <gtest/gtest.h>

#include <cstdint>

using namespace zx::effects;

namespace {

ScrollBox Units(int64_t left, int64_t bottom, int64_t right, int64_t top)
{
	const int64_t u = 65536;
	return ScrollBox{ left * u, bottom * u, right * u, top * u };
}

ScrollBox Around(int64_t x, int64_t y) { return Units(x - 8, y - 8, x + 8, y + 8); }

} // namespace

TEST(ScrollCells, NothingIsNearUntilMarked)
{
	ScrollCells cells;
	EXPECT_FALSE(cells.ComputeNear(Around(0, 0)));
	cells.Reset(Units(-1024, -1024, 1024, 1024));
	EXPECT_FALSE(cells.ComputeNear(Around(0, 0)));
}

TEST(ScrollCells, EveryBoxTouchingAMarkedOneIsNear)
{
	ScrollCells cells;
	cells.Reset(Units(-1024, -1024, 1024, 1024));
	cells.Mark(Units(100, 200, 400, 300));
	for (int64_t x = 92; x <= 408; x += 4)
		for (int64_t y = 192; y <= 308; y += 4)
			EXPECT_TRUE(cells.ComputeNear(Around(x, y))) << x << "," << y;
	EXPECT_FALSE(cells.ComputeNear(Around(-300, 250)));
	EXPECT_FALSE(cells.ComputeNear(Around(700, 250)));
	EXPECT_FALSE(cells.ComputeNear(Around(250, -200)));
	EXPECT_FALSE(cells.ComputeNear(Around(250, 700)));
}

TEST(ScrollCells, OutsideTheBoundsCountsAtTheirEdge)
{
	ScrollCells cells;
	cells.Reset(Units(0, 0, 1000, 1000));
	cells.Mark(Units(1500, 1500, 1600, 1600));
	EXPECT_TRUE(cells.ComputeNear(Around(1550, 1550)));
	EXPECT_FALSE(cells.ComputeNear(Around(-500, -500)));
	cells.Mark(Units(-900, -900, -800, -800));
	EXPECT_TRUE(cells.ComputeNear(Around(-850, -850)));
}

TEST(ScrollCells, ResetForgetsAndEmptyBoundsHoldOneCell)
{
	ScrollCells cells;
	cells.Reset(Units(0, 0, 1000, 1000));
	cells.Mark(Units(0, 0, 1000, 1000));
	EXPECT_TRUE(cells.ComputeNear(Around(500, 500)));
	cells.Reset(Units(0, 0, 1000, 1000));
	EXPECT_FALSE(cells.ComputeNear(Around(500, 500)));
	cells.Reset(Units(10, 10, 0, 0));
	cells.Mark(Units(5, 5, 6, 6));
	EXPECT_TRUE(cells.ComputeNear(Around(9000, 9000)));
}
