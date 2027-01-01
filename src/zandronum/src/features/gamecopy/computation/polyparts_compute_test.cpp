// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polyparts_compute.h"

#include <gtest/gtest.h>

using namespace zx::gamecopy;

namespace {

struct Named { int sub; PolyPart part; };

void Arrange(PolyParts &p, const std::vector<Named> &parts)
{
	p.Begin();
	for (const Named &n : parts) p.Add(n.sub, n.part);
	p.End();
}

} // namespace

TEST(PolyParts, ASubsectorIsListedOnceWithEveryPartInIt)
{
	PolyParts p;
	p.Reset(10);
	Arrange(p, { { 7, { 0, 0, 1 } }, { 3, { 0, 1, 1 } }, { 7, { 1, 0, 2 } } });
	EXPECT_EQ(p.Subsectors(), (std::vector<int>{ 7, 3 }));
	const int cell = p.CellOf(7);
	ASSERT_GE(cell, 0);
	ASSERT_EQ(p.PartsIn(cell).size(), 2u);
	EXPECT_EQ(p.PartsIn(cell)[0].poly, 0);
	EXPECT_EQ(p.PartsIn(cell)[1].poly, 1);
	EXPECT_EQ(p.Cells(), 2);
}

TEST(PolyParts, ASubsectorWithNoPartHasNoCell)
{
	PolyParts p;
	EXPECT_EQ(p.CellOf(0), -1);
	p.Reset(4);
	Arrange(p, { { 1, { 0, 0, 1 } } });
	EXPECT_EQ(p.CellOf(-1), -1);
	EXPECT_EQ(p.CellOf(4), -1);
	EXPECT_EQ(p.CellOf(2), -1);
}

TEST(PolyParts, AStampHoldsWhileThePartsDo)
{
	PolyParts p;
	p.Reset(4);
	Arrange(p, { { 1, { 0, 0, 5 } }, { 2, { 1, 0, 6 } } });
	const int still = p.CellOf(1), moving = p.CellOf(2);
	const unsigned stillStamp = p.StampOf(still), movingStamp = p.StampOf(moving);
	EXPECT_NE(stillStamp, 0u);
	EXPECT_NE(stillStamp, movingStamp);
	Arrange(p, { { 1, { 0, 0, 5 } }, { 2, { 1, 0, 7 } } });
	EXPECT_EQ(p.CellOf(1), still);
	EXPECT_EQ(p.StampOf(still), stillStamp);
	EXPECT_NE(p.StampOf(moving), movingStamp);
}

TEST(PolyParts, AStampChangesWithTheNumberOrPlaceOfParts)
{
	PolyParts p;
	p.Reset(4);
	Arrange(p, { { 1, { 0, 0, 5 } } });
	const int cell = p.CellOf(1);
	const unsigned one = p.StampOf(cell);
	Arrange(p, { { 1, { 0, 0, 5 } }, { 1, { 1, 0, 6 } } });
	const unsigned two = p.StampOf(cell);
	EXPECT_NE(two, one);
	Arrange(p, { { 1, { 0, 1, 5 } }, { 1, { 1, 0, 6 } } });
	EXPECT_NE(p.StampOf(cell), two);
}

TEST(PolyParts, ASubsectorAPolyobjectLeavesIsGoneAndKeepsItsStampForItsReturn)
{
	PolyParts p;
	p.Reset(4);
	Arrange(p, { { 1, { 0, 0, 5 } } });
	const int cell = p.CellOf(1);
	const unsigned stamp = p.StampOf(cell);
	Arrange(p, {});
	EXPECT_EQ(p.CellOf(1), -1);
	EXPECT_TRUE(p.Subsectors().empty());
	Arrange(p, { { 1, { 0, 0, 5 } } });
	EXPECT_EQ(p.CellOf(1), cell);
	EXPECT_EQ(p.StampOf(cell), stamp);
}

TEST(PolyParts, AResetForgetsTheLevel)
{
	PolyParts p;
	p.Reset(4);
	Arrange(p, { { 1, { 0, 0, 5 } } });
	p.Reset(2);
	EXPECT_EQ(p.CellOf(1), -1);
	EXPECT_EQ(p.Cells(), 0);
}
