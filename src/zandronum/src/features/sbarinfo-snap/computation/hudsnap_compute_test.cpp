// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/sbarinfo-snap/computation/hudsnap_compute.h"

#include <climits>
#include <cmath>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::sbar;

namespace {

// [MGOOOOOO] The screen pixels whose centres fall inside an image drawn width wide from start.
std::vector<int> CoveredPixels(double start, double width)
{
	std::vector<int> pixels;
	for (int px = static_cast<int>(std::floor(start)) - 1; px <= static_cast<int>(std::ceil(start + width)) + 1; px++)
	{
		double centre = px + 0.5;
		if (centre >= start && centre < start + width)
			pixels.push_back(px);
	}
	return pixels;
}

// [MGOOOOOO] The art column each pixel shows between the clip edges, cut to whole pixels as DrawGraphic's DTA_ClipLeft and DTA_ClipRight are, by nearest sampling at pixel centres.
std::vector<int> ClippedColumns(double start, double width, int artPixels, double clipLeft, double clipRight)
{
	std::vector<int> cols;
	for (int px : CoveredPixels(start, width))
		if (px >= static_cast<int>(clipLeft) && px < static_cast<int>(clipRight))
			cols.push_back(static_cast<int>((px + 0.5 - start) * artPixels / width));
	return cols;
}

// [MGOOOOOO] The art column each screen pixel shows for an image of artPixels drawn width wide from start.
std::vector<int> SampledColumns(double start, double width, int artPixels)
{
	return ClippedColumns(start, width, artPixels, INT_MIN, INT_MAX);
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

TEST(HudSnap, HalfwayRoundsDownToKeepThePixelOnTheEdge)
{
	// [MGOOOOOO] The pixel whose centre sits on a start edge is drawn, so rounding a half up would open a gap of a pixel before the image.
	EXPECT_DOUBLE_EQ(0.0, ComputeHudSnappedStart(0.5, 0.0, 32.0, 8.0));
	EXPECT_DOUBLE_EQ(-1.0, ComputeHudSnappedStart(-0.5, 0.0, 32.0, 8.0));
	EXPECT_DOUBLE_EQ(467.0, ComputeHudSnappedStart(467.5, 0.0, 32.0, 8.0));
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

TEST(HudSnap, TheStartEdgeKeepsItsPixelsAndTheFarEdgeCanMoveOne)
{
	// [MGOOOOOO] A snapped image is the same size wherever it is drawn, while its exact box rounds to a pixel more or fewer by where it starts.
	auto snapped = [](double start) { return ComputeHudSnappedStart(start, 0.0, 32.0, 8.0); };
	const double width = 8 * 3.2016, height = 8 * 3.84;
	EXPECT_EQ(235, CoveredPixels(234.78, width).front());
	EXPECT_EQ(235, CoveredPixels(snapped(234.78), width).front());
	EXPECT_EQ(259, CoveredPixels(234.78, width).back());
	EXPECT_EQ(260, CoveredPixels(snapped(234.78), width).back());
	EXPECT_EQ(736, CoveredPixels(706.56, height).back());
	EXPECT_EQ(737, CoveredPixels(snapped(706.56), height).back());
	// [MGOOOOOO] 1920x1080's 5.4 pixels a unit: a box starting 0.4 into a pixel loses its last row instead.
	EXPECT_EQ(0, CoveredPixels(snapped(0.4), 43.2).front());
	EXPECT_EQ(43, CoveredPixels(0.4, 43.2).back());
	EXPECT_EQ(42, CoveredPixels(snapped(0.4), 43.2).back());
	// [MGOOOOOO] 800x600 puts x 187 at 467.5, right where a 1x image ending at 187 stops.
	EXPECT_EQ(467, CoveredPixels(467.5, 20.0).front());
	EXPECT_EQ(467, CoveredPixels(snapped(467.5), 20.0).front());
}

TEST(HudSnap, AClipEdgeMovesWithItsImage)
{
	EXPECT_DOUBLE_EQ(771.9, ComputeHudSnappedClip(772.14, true, 766.24, 766.0));
	EXPECT_DOUBLE_EQ(240.9, ComputeHudSnappedClip(240.68, true, 234.78, 235.0));
}

TEST(HudSnap, AClipEdgeThatIsNotSetStaysPut)
{
	// [MGOOOOOO] DrawGraphic marks an unset left or top edge with 0 and an unset right or bottom edge with INT_MAX.
	EXPECT_DOUBLE_EQ(0.0, ComputeHudSnappedClip(0.0, false, 234.78, 235.0));
	EXPECT_DOUBLE_EQ(INT_MAX, ComputeHudSnappedClip(INT_MAX, false, 766.24, 766.0));
}

TEST(HudSnap, AClippedImageCutsTheSameArtWhereverItIsDrawn)
{
	// [MGOOOOOO] The scaled bar places a DrawBar's clip before the snap, so a clip left behind cuts a different art column at each start.
	const double width = 8 * 3.2016;
	auto shown = [&](double start, bool clipFollows) {
		double snapped = ComputeHudSnappedStart(start, 0.0, 32.0, 8.0);
		double left = start + 5.9, right = start + 18.9;
		if (clipFollows)
		{
			left = ComputeHudSnappedClip(left, true, start, snapped);
			right = ComputeHudSnappedClip(right, true, start, snapped);
		}
		return ClippedColumns(snapped, width, 32, left, right);
	};
	EXPECT_NE(shown(766.24, false), shown(234.78, false));
	EXPECT_EQ(shown(766.24, true), shown(234.78, true));
}
