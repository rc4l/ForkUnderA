// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/listmenu-size/computation/listmenusize_compute.h"

#include <gtest/gtest.h>

using namespace zx::listmenusize;

TEST(ListMenuSize, UnsetOrCleanDrawsOnTheCleanPage)
{
	EXPECT_TRUE(ComputeListMenuCanvas(kListMenuUnset, 0).clean);
	EXPECT_TRUE(ComputeListMenuCanvas(kListMenuClean, 0).clean);
	EXPECT_TRUE(ComputeListMenuCanvas(640, 0).clean);   // [Doruk-Aksoy] a height of none is no canvas
}

TEST(ListMenuSize, OptCleanAndAVirtualSizeDrawOnTheirOwnCanvas)
{
	const Canvas opt = ComputeListMenuCanvas(kListMenuOptClean, 0);
	EXPECT_FALSE(opt.clean); EXPECT_EQ(opt.width, 320); EXPECT_EQ(opt.height, 200);
	const Canvas big = ComputeListMenuCanvas(640, 400);
	EXPECT_FALSE(big.clean); EXPECT_EQ(big.width, 640); EXPECT_EQ(big.height, 400);
}

TEST(ListMenuSize, SizeWordsAnyCase)
{
	EXPECT_EQ(ComputeListMenuSizeWord("Clean"), kListMenuClean);
	EXPECT_EQ(ComputeListMenuSizeWord("OPTCLEAN"), kListMenuOptClean);
	EXPECT_EQ(ComputeListMenuSizeWord("cleaner"), kListMenuUnset);
	EXPECT_EQ(ComputeListMenuSizeWord("opt"), kListMenuUnset);
}

TEST(ListMenuSize, ThePointerMapsOntoTheCanvas)
{
	int x = 0, y = 0;
	// [Doruk-Aksoy] 1280x800 at clean scale 4: the screen's middle is the page's (160, 100).
	ComputeListMenuPointer(ComputeListMenuCanvas(kListMenuClean, 0), 640, 400, 1280, 800, 4, 4, 0, 0, 0, 0, x, y);
	EXPECT_EQ(x, 160); EXPECT_EQ(y, 100);
	// [Doruk-Aksoy] A 640x400 canvas fitted at (160, 0) 960 wide and 800 tall.
	const Canvas c = ComputeListMenuCanvas(640, 400);
	ComputeListMenuPointer(c, 160 + 480, 400, 1280, 800, 4, 4, 160, 0, 960, 800, x, y);
	EXPECT_EQ(x, 320); EXPECT_EQ(y, 200);
	// [Doruk-Aksoy] With no fitted rect it falls back to the clean page.
	ComputeListMenuPointer(c, 640, 400, 1280, 800, 4, 4, 0, 0, 0, 0, x, y);
	EXPECT_EQ(x, 160); EXPECT_EQ(y, 100);
	ComputeListMenuPointer(c, 640, 400, 1280, 800, 4, 4, 160, 0, 960, 0, x, y);
	EXPECT_EQ(x, 160); EXPECT_EQ(y, 100);
}
