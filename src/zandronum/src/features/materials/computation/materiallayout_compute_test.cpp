// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/materials/computation/materiallayout_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <vector>

using namespace zx::materials;

namespace {

// [rc4l] A 16 by 32 sprite with its origin at (8, 30), drawn at its size and scaled two texels to a unit across.
const MaterialSource kSprite = { 16, 32, 8, 30, 16, 32, 2.f, 1.f, 8, 30 };
// [Doruk-Aksoy] The same sprite with SPROFS placing it by (12, 20) instead.
const MaterialSource kAdjusted = { 16, 32, 8, 30, 16, 32, 2.f, 1.f, 12, 20 };
const int kNoTrim[4] = { 0, 0, 0, 0 };

// [rc4l] An RGBA picture `w` by `h`, opaque where `opaque` lists texel indices.
std::vector<unsigned char> Picture(int w, int h, std::initializer_list<int> opaque)
{
	std::vector<unsigned char> p(w * h * 4, 0);
	for (int i : opaque) p[i * 4 + 3] = 255;
	return p;
}

} // namespace

TEST(MaterialLayout, AnUnframedMaterialIsTheTexture)
{
	const MaterialLayout l = ComputeMaterialLayout(kSprite, false, false, kNoTrim);
	EXPECT_EQ(16, l.width); EXPECT_EQ(32, l.height);
	EXPECT_EQ(8, l.leftOffset); EXPECT_EQ(30, l.topOffset);
	EXPECT_EQ(16, l.renderWidth); EXPECT_EQ(32, l.renderHeight);
	EXPECT_FLOAT_EQ(-4.f, l.spriteLeft); EXPECT_FLOAT_EQ(-30.f, l.spriteTop);
	EXPECT_FLOAT_EQ(8.f, l.spriteWidth); EXPECT_FLOAT_EQ(32.f, l.spriteHeight);
	EXPECT_EQ(0.f, l.spriteU[0]); EXPECT_EQ(1.f, l.spriteU[1]);
	EXPECT_EQ(0.f, l.spriteV[0]); EXPECT_EQ(1.f, l.spriteV[1]);
}

// [rc4l] The frame adds a texel each side, moves the origin one in, and grows the drawn size by the same share.
TEST(MaterialLayout, AFramedSpriteGrowsByATexelEachSide)
{
	const MaterialLayout l = ComputeMaterialLayout(kSprite, true, false, kNoTrim);
	EXPECT_EQ(18, l.width); EXPECT_EQ(34, l.height);
	EXPECT_EQ(9, l.leftOffset); EXPECT_EQ(31, l.topOffset);
	EXPECT_EQ(18, l.renderWidth); EXPECT_EQ(34, l.renderHeight);
	EXPECT_FLOAT_EQ(-4.5f, l.spriteLeft); EXPECT_FLOAT_EQ(-31.f, l.spriteTop);
	EXPECT_FLOAT_EQ(9.f, l.spriteWidth); EXPECT_FLOAT_EQ(34.f, l.spriteHeight);
	EXPECT_EQ(1.f, l.spriteU[1]);
}

// [rc4l] Trimming to columns 4-11 and rows 2-29 cuts the rectangle and the texture coordinates to just those texels.
TEST(MaterialLayout, ATrimmedSpriteDrawsOnlyItsOpaqueTexels)
{
	const int trim[4] = { 4, 2, 8, 28 };
	const MaterialLayout l = ComputeMaterialLayout(kSprite, true, true, trim);
	EXPECT_FLOAT_EQ(-4.5f + 2.f, l.spriteLeft);
	EXPECT_FLOAT_EQ(-31.f + 2.f, l.spriteTop);
	EXPECT_FLOAT_EQ(9.f - 4.f, l.spriteWidth);
	EXPECT_FLOAT_EQ(34.f - 4.f, l.spriteHeight);
	EXPECT_FLOAT_EQ(4.f / 18.f, l.spriteU[0]);
	EXPECT_FLOAT_EQ(2.f / 34.f, l.spriteV[0]);
	EXPECT_FLOAT_EQ(1.f - 4.f / 18.f, l.spriteU[1]);
	EXPECT_FLOAT_EQ(1.f - 2.f / 34.f, l.spriteV[1]);
}

// [Doruk-Aksoy] SPROFS moves only the sprite's rectangle: the offsets walls, decals and 2D draws read stay the texture's.
TEST(MaterialLayout, SpriteOffsetsPlaceOnlyTheSprite)
{
	const MaterialLayout plain = ComputeMaterialLayout(kAdjusted, false, false, kNoTrim);
	EXPECT_EQ(8, plain.leftOffset); EXPECT_EQ(30, plain.topOffset);
	EXPECT_FLOAT_EQ(-6.f, plain.spriteLeft); EXPECT_FLOAT_EQ(-20.f, plain.spriteTop);

	const int trim[4] = { 4, 2, 8, 28 };
	const MaterialLayout framed = ComputeMaterialLayout(kAdjusted, true, true, trim);
	EXPECT_EQ(9, framed.leftOffset); EXPECT_EQ(31, framed.topOffset);
	EXPECT_FLOAT_EQ(-6.5f + 2.f, framed.spriteLeft);
	EXPECT_FLOAT_EQ(-21.f + 2.f, framed.spriteTop);
	EXPECT_FLOAT_EQ(9.f - 4.f, framed.spriteWidth);
}

TEST(TrimBorders, ASingleTexelIsNotTrimmed)
{
	const auto p = Picture(1, 1, { 0 });
	int r[4] = { -1, -1, -1, -1 };
	EXPECT_FALSE(ComputeTrimBorders(p.data(), 1, 1, r));
	EXPECT_EQ(-1, r[0]);
}

TEST(TrimBorders, AnEmptyPictureTrimsToItsCorner)
{
	const auto p = Picture(4, 4, {});
	int r[4];
	ASSERT_TRUE(ComputeTrimBorders(p.data(), 4, 4, r));
	EXPECT_EQ(0, r[0]); EXPECT_EQ(0, r[1]); EXPECT_EQ(1, r[2]); EXPECT_EQ(1, r[3]);
}

TEST(TrimBorders, AnOpaqueBlockIsCutOutOfItsBorder)
{
	// [rc4l] Texels (1,1), (2,1), (1,2) and (2,2) of a 4 by 4.
	const auto p = Picture(4, 4, { 5, 6, 9, 10 });
	int r[4];
	ASSERT_TRUE(ComputeTrimBorders(p.data(), 4, 4, r));
	EXPECT_EQ(1, r[0]); EXPECT_EQ(1, r[1]); EXPECT_EQ(2, r[2]); EXPECT_EQ(2, r[3]);
}

TEST(TrimBorders, OneOpaqueTexelTrimsToItself)
{
	const auto p = Picture(3, 3, { 4 });
	int r[4];
	ASSERT_TRUE(ComputeTrimBorders(p.data(), 3, 3, r));
	EXPECT_EQ(1, r[0]); EXPECT_EQ(1, r[1]); EXPECT_EQ(1, r[2]); EXPECT_EQ(1, r[3]);
}

TEST(TrimBorders, OpaqueEdgesKeepTheWholeWidth)
{
	const auto p = Picture(3, 2, { 0, 2 });
	int r[4];
	ASSERT_TRUE(ComputeTrimBorders(p.data(), 3, 2, r));
	EXPECT_EQ(0, r[0]); EXPECT_EQ(0, r[1]); EXPECT_EQ(3, r[2]); EXPECT_EQ(1, r[3]);
}

TEST(StoredDimension, ASideIsCappedAtTheDevicesLargest)
{
	EXPECT_EQ(100, ComputeStoredDimension(100, 0));
	EXPECT_EQ(64, ComputeStoredDimension(100, 64));
	EXPECT_EQ(32, ComputeStoredDimension(32, 64));
}

// [rc4l] A warp is first, then a camera texture, then a hardware shader (12 and up here), else the material is plain.
TEST(MaterialDraw, TheFirstThatAppliesWins)
{
	EXPECT_EQ(kDrawWarp, ComputeMaterialDraw(2, true, 13, 12));
	EXPECT_EQ(kDrawCanvas, ComputeMaterialDraw(0, true, 13, 12));
	EXPECT_EQ(kDrawUserShader, ComputeMaterialDraw(0, false, 12, 12));
	EXPECT_EQ(kDrawPlain, ComputeMaterialDraw(0, false, 3, 12));
}

TEST(MaterialDraw, OnlyAPlainMaterialWithAMatchingBrightmapTakesTheFrame)
{
	EXPECT_TRUE(ComputeMaterialExpands(kDrawPlain, false));
	EXPECT_FALSE(ComputeMaterialExpands(kDrawPlain, true));
	EXPECT_FALSE(ComputeMaterialExpands(kDrawWarp, false));
	EXPECT_FALSE(ComputeMaterialExpands(kDrawUserShader, false));
}

// [Doruk-Aksoy] The crop is the texels the trimmed quad's coordinates span on the framed texture, so a texture of only those draws the same texels.
TEST(SpriteCrop, TheCropIsWhatTheTrimmedQuadSpans)
{
	const int trim[4] = { 4, 2, 8, 28 };
	const MaterialLayout l = ComputeMaterialLayout(kSprite, true, true, trim);
	int crop[4];
	ASSERT_TRUE(ComputeSpriteCrop(trim, l.width, l.height, crop));
	EXPECT_EQ(4, crop[0]); EXPECT_EQ(2, crop[1]); EXPECT_EQ(10, crop[2]); EXPECT_EQ(30, crop[3]);
	EXPECT_FLOAT_EQ(l.spriteU[0] * l.width, (float)crop[0]);
	EXPECT_FLOAT_EQ(l.spriteU[1] * l.width, (float)(crop[0] + crop[2]));
	EXPECT_FLOAT_EQ(l.spriteV[0] * l.height, (float)crop[1]);
	EXPECT_FLOAT_EQ(l.spriteV[1] * l.height, (float)(crop[1] + crop[3]));
}

// [Doruk-Aksoy] A trim that leaves the whole framed picture gives no crop, and one narrower on either side does.
TEST(SpriteCrop, AWholePictureIsNotCropped)
{
	const int whole[4] = { 0, 0, 16, 32 };
	int crop[4];
	EXPECT_FALSE(ComputeSpriteCrop(whole, 18, 34, crop));
	const int narrower[4] = { 0, 0, 15, 32 };
	EXPECT_TRUE(ComputeSpriteCrop(narrower, 18, 34, crop));
	const int shorter[4] = { 0, 1, 16, 31 };
	EXPECT_TRUE(ComputeSpriteCrop(shorter, 18, 34, crop));
}

// [Doruk-Aksoy] A cropped layout keeps the framed sprite's rectangle and offsets, its quad spanning the whole texture.
TEST(SpriteCrop, ACroppedLayoutSpansItsWholeTexture)
{
	const int trim[4] = { 4, 2, 8, 28 };
	const MaterialLayout framed = ComputeMaterialLayout(kSprite, true, true, trim);
	const MaterialLayout l = ComputeCroppedLayout(framed);
	EXPECT_EQ(framed.width, l.width); EXPECT_EQ(framed.leftOffset, l.leftOffset);
	EXPECT_FLOAT_EQ(framed.spriteLeft, l.spriteLeft); EXPECT_FLOAT_EQ(framed.spriteHeight, l.spriteHeight);
	EXPECT_EQ(0.f, l.spriteU[0]); EXPECT_EQ(1.f, l.spriteU[1]);
	EXPECT_EQ(0.f, l.spriteV[0]); EXPECT_EQ(1.f, l.spriteV[1]);
}

// [Doruk-Aksoy] An upscaled copy takes the crop at its scale, another size widens it to whole texels, and nothing left or out of the copy is no crop.
TEST(SpriteCrop, TheCropFollowsAnUpscaledCopy)
{
	const int crop[4] = { 4, 2, 10, 30 };
	int out[4];
	ASSERT_TRUE(ComputeCropInBuffer(crop, 18, 34, 18, 34, out));
	EXPECT_EQ(4, out[0]); EXPECT_EQ(2, out[1]); EXPECT_EQ(10, out[2]); EXPECT_EQ(30, out[3]);
	ASSERT_TRUE(ComputeCropInBuffer(crop, 18, 34, 36, 68, out));
	EXPECT_EQ(8, out[0]); EXPECT_EQ(4, out[1]); EXPECT_EQ(20, out[2]); EXPECT_EQ(60, out[3]);
	ASSERT_TRUE(ComputeCropInBuffer(crop, 18, 34, 27, 51, out));
	EXPECT_EQ(6, out[0]); EXPECT_EQ(3, out[1]); EXPECT_EQ(15, out[2]); EXPECT_EQ(45, out[3]);
	ASSERT_TRUE(ComputeCropInBuffer(crop, 18, 34, 20, 40, out));
	EXPECT_EQ(4, out[0]); EXPECT_EQ(2, out[1]); EXPECT_EQ(12, out[2]); EXPECT_EQ(36, out[3]);
	EXPECT_FALSE(ComputeCropInBuffer(crop, 0, 34, 18, 34, out));
	EXPECT_FALSE(ComputeCropInBuffer(crop, 18, 0, 18, 34, out));
	EXPECT_FALSE(ComputeCropInBuffer(crop, 18, 34, 0, 34, out));
	EXPECT_FALSE(ComputeCropInBuffer(crop, 18, 34, 18, 0, out));
	const int outside[4] = { 10, 2, 10, 30 };
	EXPECT_FALSE(ComputeCropInBuffer(outside, 18, 34, 18, 34, out));
	const int below[4] = { 4, 10, 10, 30 };
	EXPECT_FALSE(ComputeCropInBuffer(below, 18, 34, 18, 34, out));
	const int left[4] = { -1, 2, 10, 30 };
	EXPECT_FALSE(ComputeCropInBuffer(left, 18, 34, 18, 34, out));
	const int above[4] = { 4, -1, 10, 30 };
	EXPECT_FALSE(ComputeCropInBuffer(above, 18, 34, 18, 34, out));
	const int empty[4] = { 4, 2, 0, 30 };
	EXPECT_FALSE(ComputeCropInBuffer(empty, 18, 34, 18, 34, out));
	const int flat[4] = { 4, 2, 10, 0 };
	EXPECT_FALSE(ComputeCropInBuffer(flat, 18, 34, 18, 34, out));
}

// [Doruk-Aksoy] The cropped texels are the picture's own, row by row.
TEST(SpriteCrop, CroppedTexelsAreThePicturesOwn)
{
	std::vector<unsigned char> src(4 * 3 * 4);
	for (size_t i = 0; i < src.size(); i++) src[i] = (unsigned char)i;
	const int rect[4] = { 1, 1, 2, 2 };
	std::vector<unsigned char> dst(2 * 2 * 4, 0);
	ComputeCropPixels(src.data(), 4, rect, dst.data());
	for (int y = 0; y < 2; y++)
		for (int x = 0; x < 2; x++)
			for (int c = 0; c < 4; c++)
				EXPECT_EQ(src[((1 + y) * 4 + 1 + x) * 4 + c], dst[(y * 2 + x) * 4 + c]);
}

// [Doruk-Aksoy] A brightmapped sprite crops only with its brightmap as its one layer, which is then cut alike.
TEST(SpriteCrop, OnlyAPlainSpriteOrOneWithJustItsBrightmapCrops)
{
	EXPECT_EQ(kCropPlain, ComputeSpriteCropLayers(0, 0, false, false));
	EXPECT_EQ(kCropWithBrightmap, ComputeSpriteCropLayers(3, 1, true, true));
	EXPECT_EQ(kCropRefused, ComputeSpriteCropLayers(3, 1, true, false));
	EXPECT_EQ(kCropRefused, ComputeSpriteCropLayers(3, 2, true, true));
	EXPECT_EQ(kCropRefused, ComputeSpriteCropLayers(5, 1, true, true));
	EXPECT_EQ(kCropRefused, ComputeSpriteCropLayers(0, 0, true, false));
	EXPECT_EQ(kCropRefused, ComputeSpriteCropLayers(0, 1, false, false));
}

TEST(SpriteCrop, CropsMatchOnlyWhenEveryEdgeDoes)
{
	const int a[4] = { 3, 4, 20, 30 };
	const int same[4] = { 3, 4, 20, 30 };
	EXPECT_TRUE(ComputeSameCrop(a, same));
	for (int i = 0; i < 4; i++)
	{
		int other[4] = { 3, 4, 20, 30 };
		other[i]++;
		EXPECT_FALSE(ComputeSameCrop(a, other));
	}
}
