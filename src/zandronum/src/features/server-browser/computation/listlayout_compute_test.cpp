// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/server-browser/computation/listlayout_compute.h"

#include <gtest/gtest.h>

using namespace zx;

namespace
{

ListLayoutIn Shipped(BrowserLayout layout = BrowserLayout::Split)
{
	ListLayoutIn in = {};
	in.layout = layout;
	in.rowsTop = 101;
	in.rowsBottom = 325;
	in.detailTop = 83;
	in.detailBottom = 333;
	in.fontHeight = 8;
	return in;
}

ListLayoutIn WithFont(BrowserLayout layout, int height, int countWidth, int pingWidth)
{
	ListLayoutIn in = Shipped(layout);
	in.ownFont = true;
	in.fontHeight = height;
	in.countWidth = countWidth;
	in.pingWidth = pingWidth;
	return in;
}

} // namespace

TEST(ListLayout, SplitIsTheMenuAsItShipped)
{
	const ListLayout l = ComputeListLayout(Shipped());
	EXPECT_FALSE(l.columns);
	EXPECT_EQ(410, l.listRight);
	EXPECT_EQ(16, l.rowHeight);
	EXPECT_EQ(14, l.visibleRows);
	EXPECT_EQ(45, l.cursorX);
	EXPECT_EQ(48, l.flagX);
	EXPECT_EQ(84, l.nameX);
	EXPECT_EQ(330, l.playersX);
	EXPECT_EQ(398, l.pingRight);

	EXPECT_EQ(418, l.detail.left);
	EXPECT_EQ(83, l.detail.top);
	EXPECT_EQ(596, l.detail.right);
	EXPECT_EQ(333, l.detail.bottom);
	EXPECT_EQ(428, l.button.left);
	EXPECT_EQ(307, l.button.top);
	EXPECT_EQ(586, l.button.right);
	EXPECT_EQ(323, l.button.bottom);
	EXPECT_EQ(301, l.infoBottom);
	EXPECT_EQ(301, l.listsBottom);
	EXPECT_EQ(88, l.filesMaxHeight);
	EXPECT_EQ(56, l.playersMaxHeight);
	EXPECT_EQ(428, l.files.left);
	EXPECT_EQ(586, l.players.right);
}

TEST(ListLayout, StackedPutsTheDetailsUnderAFullWidthList)
{
	const ListLayout l = ComputeListLayout(Shipped(BrowserLayout::Stacked));
	EXPECT_TRUE(l.columns);
	EXPECT_EQ(596, l.listRight);
	EXPECT_EQ(584, l.pingRight);
	EXPECT_EQ(516, l.playersX);
	EXPECT_EQ(8, l.visibleRows);
	EXPECT_LE(101 + l.visibleRows * l.rowHeight, l.detail.top);
	EXPECT_EQ(333, l.detail.bottom);
}

TEST(ListLayout, StackedColumnsStayApartAndInsideTheStrip)
{
	const ListLayout l = ComputeListLayout(Shipped(BrowserLayout::Stacked));
	EXPECT_LT(l.detail.left, l.info.left);
	EXPECT_LT(l.info.right, l.files.left);
	EXPECT_LT(l.files.left, l.files.right);
	EXPECT_LT(l.files.right, l.players.left);
	EXPECT_LT(l.players.right, l.detail.right);
	EXPECT_EQ(l.info.left, l.button.left);
	EXPECT_EQ(l.info.right, l.button.right);
	EXPECT_LT(l.infoBottom, l.button.top);
	EXPECT_LT(l.button.bottom, l.detail.bottom);
	EXPECT_EQ(l.button.bottom, l.listsBottom);
}

TEST(ListLayout, ClassicLeavesRoomForItsCursorBeforeTheRow)
{
	const ListLayout stacked = ComputeListLayout(Shipped(BrowserLayout::Stacked));
	const ListLayout classic = ComputeListLayout(Shipped(BrowserLayout::Classic));
	EXPECT_TRUE(classic.columns);
	EXPECT_EQ(stacked.detail.top, classic.detail.top);
	EXPECT_EQ(54, classic.cursorX);
	EXPECT_EQ(66, classic.flagX);
	EXPECT_EQ(102, classic.nameX);
	EXPECT_EQ(stacked.playersX, classic.playersX);
}

TEST(ListLayout, RowsGrowWithAFontOfTheirOwn)
{
	EXPECT_EQ(20, ComputeListLayout(WithFont(BrowserLayout::Split, 16, 0, 0)).rowHeight);
	EXPECT_EQ(11, ComputeListLayout(WithFont(BrowserLayout::Split, 16, 0, 0)).visibleRows);
	EXPECT_EQ(16, ComputeListLayout(WithFont(BrowserLayout::Split, 6, 0, 0)).rowHeight);
}

TEST(ListLayout, ATallShippedFontKeepsTheShippedRows)
{
	ListLayoutIn in = Shipped();
	in.fontHeight = 15;
	EXPECT_EQ(16, ComputeListLayout(in).rowHeight);
}

TEST(ListLayout, AChosenRowHeightIsNeverLessThanItsText)
{
	ListLayoutIn in = Shipped();
	in.rowHeight = 28;
	EXPECT_EQ(28, ComputeListLayout(in).rowHeight);
	EXPECT_EQ(8, ComputeListLayout(in).visibleRows);
	in.rowHeight = 12;
	in.fontHeight = 14;
	EXPECT_EQ(16, ComputeListLayout(in).rowHeight);
}

TEST(ListLayout, AtLeastOneRowIsAlwaysShown)
{
	ListLayoutIn in = Shipped();
	in.rowHeight = 32;
	in.rowsBottom = in.rowsTop + 10;
	EXPECT_EQ(1, ComputeListLayout(in).visibleRows);
}

TEST(ListLayout, WideDigitsPushThePlayerColumnLeft)
{
	EXPECT_EQ(398 - (70 + 12 + 42 + 8), ComputeListLayout(WithFont(BrowserLayout::Split, 16, 70, 42)).playersX);
	EXPECT_EQ(330, ComputeListLayout(WithFont(BrowserLayout::Split, 8, 20, 20)).playersX);
	ListLayoutIn in = Shipped();
	in.countWidth = 200;
	EXPECT_EQ(330, ComputeListLayout(in).playersX);
}
