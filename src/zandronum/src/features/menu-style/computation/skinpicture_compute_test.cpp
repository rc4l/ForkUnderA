// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/menu-style/computation/skinpicture_compute.h"

#include <cstddef>
#include <vector>

using namespace zx;

namespace
{

StylePicture Bordered(int border, bool tile = false)
{
	StylePicture p;
	p.left = p.top = p.right = p.bottom = border;
	p.tile = tile;
	return p;
}

PictureRect Rect(int x, int y, int w, int h)
{
	const PictureRect r = { x, y, w, h };
	return r;
}

// [Doruk-Aksoy] How many draws show each pixel of a `w` by `h` screen.
std::vector<int> Coverage(const std::vector<PictureDraw> &draws, int w, int h)
{
	std::vector<int> hits(static_cast<std::size_t>(w * h), 0);
	for (const PictureDraw &d : draws)
	{
		for (int y = d.clipTop; y < d.clipBottom; ++y)
		{
			for (int x = d.clipLeft; x < d.clipRight; ++x)
				++hits.at(static_cast<std::size_t>(y * w + x));
		}
	}
	return hits;
}

void ExpectCovered(const std::vector<PictureDraw> &draws, const PictureRect &r, int w, int h)
{
	const std::vector<int> hits = Coverage(draws, w, h);
	for (int y = 0; y < h; ++y)
	{
		for (int x = 0; x < w; ++x)
		{
			const bool in = x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
			ASSERT_EQ(in ? 1 : 0, hits[static_cast<std::size_t>(y * w + x)]) << x << "," << y;
		}
	}
}

TEST(SkinPictureTest, NoBorderIsOneStretchedDraw)
{
	const std::vector<PictureDraw> d = ComputePictureDraws(StylePicture(), 10, 20, Rect(5, 6, 70, 80), 2, -1, -1);
	ASSERT_EQ(1u, d.size());
	EXPECT_DOUBLE_EQ(5, d[0].x);
	EXPECT_DOUBLE_EQ(6, d[0].y);
	EXPECT_DOUBLE_EQ(70, d[0].w);
	EXPECT_DOUBLE_EQ(80, d[0].h);
	ExpectCovered(d, Rect(5, 6, 70, 80), 100, 100);
}

TEST(SkinPictureTest, NinePiecesCoverTheRectOnceWithCornersAtScale)
{
	const std::vector<PictureDraw> d = ComputePictureDraws(Bordered(4), 16, 16, Rect(3, 2, 60, 50), 2, -1, -1);
	ASSERT_EQ(9u, d.size());
	ExpectCovered(d, Rect(3, 2, 60, 50), 70, 60);

	// [Doruk-Aksoy] The top left corner is the picture at twice its size, its first 4 pixels showing.
	EXPECT_DOUBLE_EQ(3, d[0].x);
	EXPECT_DOUBLE_EQ(32, d[0].w);
	EXPECT_EQ(11, d[0].clipRight);
	EXPECT_EQ(10, d[0].clipBottom);

	// [Doruk-Aksoy] The bottom right corner ends where the rect does.
	EXPECT_DOUBLE_EQ(63, d[8].x + d[8].w);
	EXPECT_EQ(55, d[8].clipLeft);

	// [Doruk-Aksoy] The middle maps the picture's pixels 4 to 12 onto the space between the corners.
	const double perPixel = d[4].w / 16;
	EXPECT_NEAR(11, d[4].x + 4 * perPixel, 1e-9);
	EXPECT_NEAR(55, d[4].x + 12 * perPixel, 1e-9);
}

TEST(SkinPictureTest, EdgesShareARectTooSmallForThem)
{
	const std::vector<PictureDraw> d = ComputePictureDraws(Bordered(6), 16, 16, Rect(0, 0, 10, 8), 2, -1, -1);
	ExpectCovered(d, Rect(0, 0, 10, 8), 12, 12);
	EXPECT_EQ(4u, d.size());
	EXPECT_EQ(5, d[0].clipRight);
	EXPECT_EQ(4, d[0].clipBottom);
}

TEST(SkinPictureTest, EdgesWiderThanThePictureLeaveAMiddle)
{
	ExpectCovered(ComputePictureDraws(Bordered(50), 9, 9, Rect(0, 0, 40, 30), 1, -1, -1), Rect(0, 0, 40, 30), 40, 30);
	ExpectCovered(ComputePictureDraws(Bordered(50), 1, 2, Rect(0, 0, 40, 30), 1, -1, -1), Rect(0, 0, 40, 30), 40, 30);
}

TEST(SkinPictureTest, TilesRepeatTheMiddleAtScale)
{
	const std::vector<PictureDraw> d = ComputePictureDraws(StylePicture(Bordered(0, true)), 10, 10, Rect(0, 0, 50, 20), 2, -1, -1);
	ASSERT_EQ(3u, d.size());
	ExpectCovered(d, Rect(0, 0, 50, 20), 50, 20);
	EXPECT_DOUBLE_EQ(20, d[1].x);
	EXPECT_DOUBLE_EQ(20, d[1].w);
	EXPECT_EQ(50, d[2].clipRight);

	ExpectCovered(ComputePictureDraws(Bordered(3, true), 11, 13, Rect(1, 1, 47, 39), 1.5, -1, -1), Rect(1, 1, 47, 39), 50, 50);
}

TEST(SkinPictureTest, TinyTilesAreEnlargedToTheLimit)
{
	const std::vector<PictureDraw> d = ComputePictureDraws(Bordered(0, true), 1, 1, Rect(0, 0, 640, 320), 1, -1, -1);
	EXPECT_EQ(static_cast<std::size_t>(kMaxTiles * kMaxTiles), d.size());
	ExpectCovered(d, Rect(0, 0, 640, 320), 640, 320);
}

TEST(SkinPictureTest, AViewportCutsRowsAndDropsPiecesOutsideIt)
{
	const std::vector<PictureDraw> d = ComputePictureDraws(Bordered(4), 16, 16, Rect(0, 0, 40, 40), 1, 10, 30);
	ASSERT_EQ(3u, d.size());
	ExpectCovered(d, Rect(0, 10, 40, 20), 40, 40);
}

TEST(SkinPictureTest, NothingToDrawIsNoDraws)
{
	EXPECT_TRUE(ComputePictureDraws(StylePicture(), 0, 4, Rect(0, 0, 5, 5), 1, -1, -1).empty());
	EXPECT_TRUE(ComputePictureDraws(StylePicture(), 4, 0, Rect(0, 0, 5, 5), 1, -1, -1).empty());
	EXPECT_TRUE(ComputePictureDraws(StylePicture(), 4, 4, Rect(0, 0, 0, 5), 1, -1, -1).empty());
	EXPECT_TRUE(ComputePictureDraws(StylePicture(), 4, 4, Rect(0, 0, 5, 0), 1, -1, -1).empty());
	EXPECT_TRUE(ComputePictureDraws(StylePicture(), 4, 4, Rect(0, 0, 5, 5), 0, -1, -1).empty());
	EXPECT_TRUE(ComputeBackdropDraws(BackdropFit::Fill, 0, 0, 320, 200, 1).empty());
}

TEST(SkinPictureTest, ABackdropFillsStretchesOrTiles)
{
	const std::vector<PictureDraw> fill = ComputeBackdropDraws(BackdropFit::Fill, 320, 200, 1920, 1080, 2);
	ASSERT_EQ(1u, fill.size());
	EXPECT_DOUBLE_EQ(1920, fill[0].w);
	EXPECT_DOUBLE_EQ(1200, fill[0].h);
	EXPECT_DOUBLE_EQ(-60, fill[0].y);
	EXPECT_EQ(1080, fill[0].clipBottom);

	const std::vector<PictureDraw> tall = ComputeBackdropDraws(BackdropFit::Fill, 100, 50, 100, 100, 2);
	EXPECT_DOUBLE_EQ(200, tall[0].w);
	EXPECT_DOUBLE_EQ(-50, tall[0].x);

	const std::vector<PictureDraw> stretch = ComputeBackdropDraws(BackdropFit::Stretch, 320, 200, 1920, 1080, 2);
	ASSERT_EQ(1u, stretch.size());
	EXPECT_DOUBLE_EQ(1080, stretch[0].h);

	ExpectCovered(ComputeBackdropDraws(BackdropFit::Tile, 64, 64, 200, 100, 1), Rect(0, 0, 200, 100), 200, 100);
	EXPECT_EQ(8u, ComputeBackdropDraws(BackdropFit::Tile, 64, 64, 200, 100, 1).size());
}

TEST(SkinPictureTest, AFittedPictureShrinksAndNeverGrows)
{
	EXPECT_EQ(8, ComputeFittedPicture(8, 8, 10, 10).w);
	EXPECT_EQ(10, ComputeFittedPicture(40, 20, 10, 10).w);
	EXPECT_EQ(5, ComputeFittedPicture(40, 20, 10, 10).h);
	EXPECT_EQ(10, ComputeFittedPicture(20, 40, 10, 10).h);
	EXPECT_EQ(1, ComputeFittedPicture(1000, 2, 10, 10).h);
	EXPECT_EQ(0, ComputeFittedPicture(0, 2, 10, 10).w);
	EXPECT_EQ(0, ComputeFittedPicture(2, 0, 10, 10).w);
	EXPECT_EQ(0, ComputeFittedPicture(2, 2, 0, 10).w);
	EXPECT_EQ(0, ComputeFittedPicture(2, 2, 10, 0).w);
}

} // namespace
