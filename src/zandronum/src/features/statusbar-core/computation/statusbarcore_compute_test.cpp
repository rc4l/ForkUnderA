// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/statusbar-core/computation/statusbarcore_compute.h"

#include <gtest/gtest.h>

using namespace zx::sbarcore;

TEST(StatusBarCore, FormatNumberPadsClampsAndHidesZero)
{
	EXPECT_EQ("", ComputeFormatNumber(0, 3, 0, FNF_WHENNOTZERO, "x"));
	EXPECT_EQ("x7", ComputeFormatNumber(7, 0, 0, FNF_WHENNOTZERO, "x"));
	EXPECT_EQ("  7", ComputeFormatNumber(7, 3, 0, 0, ""));
	EXPECT_EQ("007", ComputeFormatNumber(7, 3, 0, FNF_FILLZEROS, ""));
	EXPECT_EQ("99", ComputeFormatNumber(12345, 0, 2, 0, ""));
	// [rc4l] UZDoom's lower bound has one digit fewer than the upper.
	EXPECT_EQ("-9", ComputeFormatNumber(-12345, 0, 2, 0, ""));
	EXPECT_EQ("12345", ComputeFormatNumber(12345, 0, 10, 0, ""));
}

TEST(StatusBarCore, AZeroResolutionIsThreeTwentyByTwoHundred)
{
	int h = 0, v = 0;
	ComputeValidResolution(h, v);
	EXPECT_EQ(320, h);
	EXPECT_EQ(200, v);
	h = 640;
	v = 480;
	ComputeValidResolution(h, v);
	EXPECT_EQ(640, h);
	EXPECT_EQ(480, v);
}

TEST(StatusBarCore, CleanFactorsPickTheCloserPairAndMatch)
{
	int x = 0, y = 0;
	// [rc4l] 16:9 at 1920x1080 against 320x200: the aspect-corrected pair is 4 and 5, so both become 4.
	ComputeCleanFactors(320, 200, 1920, 1080, false, 36, x, y);
	EXPECT_EQ(4, x);
	EXPECT_EQ(4, y);
	// [rc4l] 720x480 with a 4:3 multiplier: the real pair 2,2 is closer than the corrected 3,2.
	ComputeCleanFactors(320, 200, 720, 480, false, 64, x, y);
	EXPECT_EQ(2, x);
	EXPECT_EQ(2, y);
	// [rc4l] A tall screen corrects the height instead, and a tiny one still scales by 1.
	ComputeCleanFactors(320, 200, 960, 1280, true, 54, x, y);
	EXPECT_EQ(3, x);
	EXPECT_EQ(3, y);
	ComputeCleanFactors(320, 200, 100, 100, false, 48, x, y);
	EXPECT_EQ(1, x);
	EXPECT_EQ(1, y);
}

TEST(StatusBarCore, ABarIsCentredAtItsDesignAspect)
{
	// [rc4l] 320x200 keeps 4:3 on a wide screen: full height, centred.
	BarScale wide = ComputeBarScale(1920, 1080, 320, 200, 32);
	EXPECT_EQ(240, wide.StX);
	EXPECT_EQ(0, wide.StY);
	EXPECT_DOUBLE_EQ(4.5, wide.ScaleX);
	EXPECT_DOUBLE_EQ(5.4, wide.ScaleY);
	EXPECT_EQ(907, wide.SBarTop);
	// [rc4l] A narrow screen keeps the full width and drops the bar to the bottom.
	BarScale tall = ComputeBarScale(800, 1000, 400, 200, 0);
	EXPECT_EQ(0, tall.StX);
	EXPECT_EQ(600, tall.StY);
	EXPECT_DOUBLE_EQ(2.0, tall.ScaleX);
	EXPECT_DOUBLE_EQ(2.0, tall.ScaleY);
	BarScale defaulted = ComputeBarScale(640, 400, 0, 0, 0);
	EXPECT_EQ(53, defaulted.StX);
	EXPECT_DOUBLE_EQ(1.6666666666666667, defaulted.ScaleX);
	BarScale doubled = ComputeBarScale(1280, 800, 640, 400, 0);
	EXPECT_DOUBLE_EQ(1.6666666666666667, doubled.ScaleX);
}

TEST(StatusBarCore, AutoAlignPicksTheCornerFromTheSigns)
{
	EXPECT_EQ(DI_SCREEN_LEFT | DI_SCREEN_TOP, ComputeAutoAlign(0, 1, 1));
	EXPECT_EQ(DI_SCREEN_RIGHT | DI_SCREEN_BOTTOM, ComputeAutoAlign(0, -1, -1));
	EXPECT_EQ(DI_SCREEN_HCENTER, ComputeAutoAlign(DI_SCREEN_HCENTER, -1, -1));
}

TEST(StatusBarCore, AnItemFitsItsBox)
{
	ItemBox plain = ComputeItemBox(10, 20, 2, 4, -1, -1, 2, 3, 0);
	EXPECT_DOUBLE_EQ(20, plain.W);
	EXPECT_DOUBLE_EQ(60, plain.H);
	EXPECT_DOUBLE_EQ(6, plain.Left);
	EXPECT_DOUBLE_EQ(12, plain.Top);
	// [rc4l] Shrunk to the tighter side, never grown without DI_FORCESCALE.
	ItemBox shrunk = ComputeItemBox(10, 20, 2, 4, 5, 40, 1, 1, 0);
	EXPECT_DOUBLE_EQ(5, shrunk.W);
	EXPECT_DOUBLE_EQ(10, shrunk.H);
	EXPECT_DOUBLE_EQ(1, shrunk.Left);
	ItemBox kept = ComputeItemBox(10, 20, 0, 0, 50, 50, 1, 1, 0);
	EXPECT_DOUBLE_EQ(10, kept.W);
	// [rc4l] Forced: grows, by the height when it is the smaller scale or the width is unset.
	ItemBox grown = ComputeItemBox(10, 20, 0, 0, 30, 40, 1, 1, DI_FORCESCALE);
	EXPECT_DOUBLE_EQ(20, grown.W);
	EXPECT_DOUBLE_EQ(40, grown.H);
	ItemBox byWidth = ComputeItemBox(10, 20, 0, 0, 30, 90, 1, 1, DI_FORCESCALE);
	EXPECT_DOUBLE_EQ(30, byWidth.W);
	ItemBox heightOnly = ComputeItemBox(10, 20, 0, 0, 0, 40, 1, 1, DI_FORCESCALE);
	EXPECT_DOUBLE_EQ(20, heightOnly.W);
	// [rc4l] A height of -1 is unset even when the width is set.
	ItemBox widthOnly = ComputeItemBox(10, 20, 0, 0, 5, -1, 1, 1, 0);
	EXPECT_DOUBLE_EQ(5, widthOnly.W);
	ItemBox filled = ComputeItemBox(10, 20, 2, 4, 7, 9, 1, 1, DI_FORCEFILL);
	EXPECT_DOUBLE_EQ(7, filled.W);
	EXPECT_DOUBLE_EQ(9, filled.H);
	EXPECT_DOUBLE_EQ(0, filled.Left);
}

TEST(StatusBarCore, AnchorsMoveToTheTopLeft)
{
	const ItemBox box = { 10, 20, 2, 4 };
	double x = 100, y = 100;
	ComputeItemAnchor(0, box, x, y);
	EXPECT_DOUBLE_EQ(95, x);
	EXPECT_DOUBLE_EQ(80, y);
	x = y = 100;
	ComputeItemAnchor(DI_ITEM_LEFT | DI_ITEM_TOP, box, x, y);
	EXPECT_DOUBLE_EQ(100, x);
	EXPECT_DOUBLE_EQ(100, y);
	x = y = 100;
	ComputeItemAnchor(DI_ITEM_RIGHT | DI_ITEM_VCENTER, box, x, y);
	EXPECT_DOUBLE_EQ(90, x);
	EXPECT_DOUBLE_EQ(90, y);
	x = y = 100;
	ComputeItemAnchor(DI_ITEM_HOFFSET | DI_ITEM_VOFFSET, box, x, y);
	EXPECT_DOUBLE_EQ(98, x);
	EXPECT_DOUBLE_EQ(96, y);
	x = y = 100;
	ComputeItemAnchor(DI_ITEM_RELCENTER, box, x, y);
	EXPECT_DOUBLE_EQ(93, x);
	EXPECT_DOUBLE_EQ(86, y);
	x = y = 100;
	ComputeItemAnchor(DI_ITEM_RELCENTER | DI_MIRROR | DI_MIRRORY, box, x, y);
	EXPECT_DOUBLE_EQ(97, x);
	EXPECT_DOUBLE_EQ(94, y);
}

TEST(StatusBarCore, FullscreenPlacesCountFromTheirCorner)
{
	double x = 10, y = -20, w = 5, h = 6;
	ComputeFullscreenPlace(DI_SCREEN_RIGHT | DI_SCREEN_BOTTOM, 800, 600, 2, 3, x, y, w, h);
	EXPECT_DOUBLE_EQ(820, x);
	EXPECT_DOUBLE_EQ(540, y);
	EXPECT_DOUBLE_EQ(10, w);
	EXPECT_DOUBLE_EQ(18, h);
	x = y = 0;
	ComputeFullscreenPlace(DI_SCREEN_HCENTER | DI_SCREEN_VCENTER, 801, 601, 1, 1, x, y, w, h);
	EXPECT_DOUBLE_EQ(400, x);
	EXPECT_DOUBLE_EQ(300, y);
	x = y = 1;
	ComputeFullscreenPlace(DI_SCREEN_LEFT | DI_SCREEN_TOP, 800, 600, 1, 1, x, y, w, h);
	EXPECT_DOUBLE_EQ(1, x);
	EXPECT_DOUBLE_EQ(1, y);
}

TEST(StatusBarCore, BarPlacesScaleFromTheBarsCorner)
{
	const BarScale bar = { 240, 10, 900, 4.5, 5.4 };
	double x = 10, y = 10, w = 2, h = 2;
	ComputeBarPlace(bar, x, y, w, h);
	EXPECT_DOUBLE_EQ(285, x);
	EXPECT_DOUBLE_EQ(64, y);
	EXPECT_DOUBLE_EQ(9, w);
	EXPECT_DOUBLE_EQ(10.8, h);
}

TEST(StatusBarCore, PixelRectsTakeTheirSizeFromTheFarEdge)
{
	const PixelRect r = ComputePixelRect(3.5, 3.5, 5.5, 5.5);
	EXPECT_EQ(3, r.X);
	EXPECT_EQ(3, r.Y);
	EXPECT_EQ(6, r.W);
	EXPECT_EQ(6, r.H);
}

TEST(StatusBarCore, TextShiftsByItsAlignment)
{
	EXPECT_DOUBLE_EQ(0, ComputeTextAlignShift(0, 40));
	EXPECT_DOUBLE_EQ(40, ComputeTextAlignShift(DI_TEXT_ALIGN_RIGHT, 40));
	EXPECT_DOUBLE_EQ(20, ComputeTextAlignShift(DI_TEXT_ALIGN_CENTER, 40));
}

TEST(StatusBarCore, GlyphsSitInTheirCellAndAdvance)
{
	EXPECT_DOUBLE_EQ(0, ComputeCellShift(Mono_Off, 10, 4));
	EXPECT_DOUBLE_EQ(0, ComputeCellShift(Mono_CellLeft, 10, 4));
	EXPECT_DOUBLE_EQ(3, ComputeCellShift(Mono_CellCenter, 10, 4));
	EXPECT_DOUBLE_EQ(6, ComputeCellShift(Mono_CellRight, 10, 4));
	EXPECT_DOUBLE_EQ(20, ComputeGlyphAdvance(true, 10, 4, 1, 2));
	EXPECT_DOUBLE_EQ(23, ComputeGlyphAdvance(false, 2, 8, -2, 2));
}

TEST(StatusBarCore, AStatusBarClassWinsWhenItCameLast)
{
	EXPECT_FALSE(ComputeUseStatusBarClass(false, 5, -1, -1));
	EXPECT_TRUE(ComputeUseStatusBarClass(true, 5, 1, -1));
	EXPECT_TRUE(ComputeUseStatusBarClass(true, 5, 5, 5));
	EXPECT_FALSE(ComputeUseStatusBarClass(true, 5, 6, -1));
	EXPECT_FALSE(ComputeUseStatusBarClass(true, 5, 1, 6));
}
