// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/sbarinfo-snap/computation/hudsnap_compute.h"

#include <cmath>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::sbar;

namespace {

// [MGOOOOOO] The art column each screen pixel shows for an image of artPixels drawn width wide from start, by nearest sampling at pixel centres.
std::vector<int> SampledColumns(double start, double width, int artPixels)
{
	std::vector<int> cols;
	for (int px = static_cast<int>(std::floor(start)) - 1; px <= static_cast<int>(std::ceil(start + width)) + 1; px++)
	{
		double centre = px + 0.5;
		if (centre < start || centre >= start + width)
			continue;
		cols.push_back(static_cast<int>((centre - start) * artPixels / width));
	}
	return cols;
}

} // namespace

TEST(HudSnap, PlainArtKeepsItsExactStart)
{
	// [MGOOOOOO] A 1x image (bars, frames) keeps its sub-pixel start, so its seams with neighbours never change.
	EXPECT_DOUBLE_EQ(766.24, ComputeHudSnappedStart(766.24, 0.0, 8.0, 8.0));
	EXPECT_DOUBLE_EQ(706.56, ComputeHudSnappedStart(706.56, 0.0, 16.0, 32.0));
}

TEST(HudSnap, FinerArtStartsOnTheNearestWholePixel)
{
	// [MGOOOOOO] MM8BDM v6c's 32x32 portraits in an 8x8-unit box at 1366x768: horizontal HUD at (186,184), vertical at (20,0).
	EXPECT_DOUBLE_EQ(766.0, ComputeHudSnappedStart(766.24, 0.0, 32.0, 8.0));
	EXPECT_DOUBLE_EQ(707.0, ComputeHudSnappedStart(706.56, 0.0, 32.0, 8.0));
	EXPECT_DOUBLE_EQ(235.0, ComputeHudSnappedStart(234.78, 0.0, 32.0, 8.0));
	EXPECT_DOUBLE_EQ(0.0, ComputeHudSnappedStart(0.0, 0.0, 32.0, 8.0));
}

TEST(HudSnap, HalfwayRoundsUp)
{
	EXPECT_DOUBLE_EQ(1.0, ComputeHudSnappedStart(0.5, 0.0, 32.0, 8.0));
	EXPECT_DOUBLE_EQ(0.0, ComputeHudSnappedStart(-0.5, 0.0, 32.0, 8.0));
}

TEST(HudSnap, TheDrawnCornerIsWhatLandsOnAPixel)
{
	// [MGOOOOOO] A texture offset moves the drawn corner away from the start, so the corner is what gets rounded.
	EXPECT_DOUBLE_EQ(10.5, ComputeHudSnappedStart(10.3, 2.5, 32.0, 8.0));
	EXPECT_DOUBLE_EQ(7.0 - 1.25, ComputeHudSnappedStart(5.9, -1.25, 32.0, 8.0));
}

TEST(HudSnap, NotANumberIsLeftAlone)
{
	// [MGOOOOOO] A texture with no size gives no art density, so its start is kept.
	EXPECT_DOUBLE_EQ(5.25, ComputeHudSnappedStart(5.25, 0.0, NAN, 8.0));
}

TEST(HudSnap, OnePortraitSamplesTheSameArtWhereverItIsDrawn)
{
	// [MGOOOOOO] The fault this fixes: at 3.2016 pixels a unit, 32 art pixels squeezed into 25.6 drop different columns at each start.
	const double width = 8 * 3.2016;
	EXPECT_NE(SampledColumns(766.24, width, 32), SampledColumns(234.78, width, 32));
	EXPECT_EQ(SampledColumns(ComputeHudSnappedStart(766.24, 0.0, 32.0, 8.0), width, 32),
	          SampledColumns(ComputeHudSnappedStart(234.78, 0.0, 32.0, 8.0), width, 32));
	const double height = 8 * 3.84;
	EXPECT_NE(SampledColumns(706.56, height, 32), SampledColumns(0.0, height, 32));
	EXPECT_EQ(SampledColumns(ComputeHudSnappedStart(706.56, 0.0, 32.0, 8.0), height, 32),
	          SampledColumns(ComputeHudSnappedStart(0.0, 0.0, 32.0, 8.0), height, 32));
}
