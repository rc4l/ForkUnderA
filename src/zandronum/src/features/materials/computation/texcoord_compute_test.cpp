// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/materials/computation/texcoord_compute.h"

#include <gtest/gtest.h>

namespace {

// [rc4l] 48.16 fixed point from raw units, 65536 to one.
fixed_t Fx(long long raw) { return fixed_t::FromRaw(raw); }

const fixed_t kOne = Fx(65536);
const fixed_t kHalf = Fx(32768);
const fixed_t kTwo = Fx(131072);
const fixed_t kOffset = Fx(16 * 65536);

} // namespace

TEST(TexCoord, AnUnscaledOffsetIsTheOffset)
{
	EXPECT_EQ(kOffset, ComputeTexCoordOffset(kOffset, kOne, false));
	// [rc4l] World panning keeps a scaled texture's offset in map units.
	EXPECT_EQ(kOffset, ComputeTexCoordOffset(kOffset, kHalf, true));
	// [Doruk-Aksoy] A sidedef's scale does not divide a world-panned offset either (UZDoom f373752b4f).
	EXPECT_EQ(kOffset, ComputeTexCoordOffset(kOffset, kTwo, true));
}

TEST(TexCoord, TheTexturesScaleDividesTheOffset)
{
	// [rc4l] A texture drawn at half size moves twice as many texels for an offset.
	EXPECT_EQ(Fx(32 * 65536), ComputeTexCoordOffset(kOffset, kHalf, false));
	EXPECT_EQ(Fx(8 * 65536), ComputeTexCoordOffset(kOffset, kTwo, false));
}

// [Doruk-Aksoy] A flipped texture's offset moves it the way the unflipped one's does (UZDoom 32da1de).
TEST(TexCoord, AFlippedScaleKeepsTheOffsetsDirection)
{
	EXPECT_EQ(kOffset, ComputeTexCoordOffset(kOffset, -kOne, false));
	EXPECT_EQ(Fx(32 * 65536), ComputeTexCoordOffset(kOffset, -kHalf, false));
	EXPECT_EQ(Fx(-8 * 65536), ComputeTexCoordOffset(-kOffset, -kTwo, false));
}

TEST(TexCoord, TheWidthOffsetsWrapAt)
{
	EXPECT_EQ(Fx(64), ComputeTexAdjustWidth(128, 64, kTwo, false));
	EXPECT_EQ(Fx(128), ComputeTexAdjustWidth(128, 64, kOne, true));
	EXPECT_EQ(Fx(32), ComputeTexAdjustWidth(128, 64, kTwo, true));
	// [Doruk-Aksoy] A flipped sidedef wraps at the width its size draws.
	EXPECT_EQ(Fx(128), ComputeTexAdjustWidth(128, 64, -kOne, true));
	EXPECT_EQ(Fx(32), ComputeTexAdjustWidth(128, 64, -kTwo, true));
}

// [rc4l] At the sidedef's own scale a material is drawn at its size and its texture's scale.
TEST(TexCoord, AnUnscaledSideKeepsTheMaterialsSizes)
{
	const TexCoordSource src = { 64, 128, 32, 64, kTwo, kTwo, false, true };
	FTexCoordInfo tci;
	ComputeTexCoordInfo(src, kOne, kOne, &tci);
	EXPECT_EQ(32, tci.mRenderWidth); EXPECT_EQ(64, tci.mRenderHeight);
	EXPECT_EQ(kTwo, tci.mScaleX); EXPECT_EQ(kTwo, tci.mScaleY);
	EXPECT_EQ(kOne, tci.mTempScaleX); EXPECT_EQ(kOne, tci.mTempScaleY);
	EXPECT_TRUE(tci.mWorldPanning);
	EXPECT_EQ(64, tci.mWidth);
}

// [rc4l] A side scaled by two halves the drawn size, rounding an odd half up.
TEST(TexCoord, AScaledSideDividesTheSizeRoundingUp)
{
	const TexCoordSource src = { 65, 64, 65, 64, kOne, kOne, false, false };
	FTexCoordInfo tci;
	ComputeTexCoordInfo(src, kTwo, kTwo, &tci);
	EXPECT_EQ(33, tci.mRenderWidth); EXPECT_EQ(32, tci.mRenderHeight);
	EXPECT_EQ(kTwo, tci.mScaleX); EXPECT_EQ(kTwo, tci.mTempScaleX);
	EXPECT_FALSE(tci.mWorldPanning);
}

// [Doruk-Aksoy] UZDoom's ceil of 128 texels over 1.5 and 0.6 (85.33 and 213.33 up to 86 and 214), where rounding to nearest gave 85 and 213.
TEST(TexCoord, AScaledSizeRoundsAThirdUp)
{
	EXPECT_EQ(86, ComputeScaledRenderSize(128, Fx(98304)));
	EXPECT_EQ(214, ComputeScaledRenderSize(128, Fx(39322)));
	EXPECT_EQ(33, ComputeScaledRenderSize(65, kTwo));
	EXPECT_EQ(32, ComputeScaledRenderSize(64, kTwo));
}

// [Doruk-Aksoy] 0.2 and 0.8 are stored a hair off, 640.01 and 159.998 texels, yet the written scale divides 128 exactly, so the size is the whole number.
TEST(TexCoord, AScaleStoredAHairOffKeepsItsWholeSize)
{
	EXPECT_EQ(640, ComputeScaledRenderSize(128, Fx(13107)));
	EXPECT_EQ(160, ComputeScaledRenderSize(128, Fx(52429)));
	EXPECT_EQ(160, ComputeScaledRenderSize(64, Fx(26214)));
}

// [Doruk-Aksoy] A flipped scale rounds toward zero as ceil does, and the whole number holds through the stored hair too.
TEST(TexCoord, AFlippedScaleRoundsTowardZero)
{
	EXPECT_EQ(-85, ComputeScaledRenderSize(128, Fx(-98304)));
	EXPECT_EQ(-128, ComputeScaledRenderSize(128, Fx(-65536)));
	EXPECT_EQ(-160, ComputeScaledRenderSize(128, Fx(-52429)));
	EXPECT_EQ(-640, ComputeScaledRenderSize(128, Fx(-13107)));
}

// [Doruk-Aksoy] A scale multiplied down to nothing keeps the texture's size rather than dividing by zero.
TEST(TexCoord, AZeroScaleKeepsTheSize)
{
	EXPECT_EQ(64, ComputeScaledRenderSize(64, Fx(0)));
}

// [Doruk-Aksoy] The info takes its scaled sizes from ComputeScaledRenderSize on both axes.
TEST(TexCoord, TheInfoRoundsAScaledSideUp)
{
	const TexCoordSource src = { 128, 128, 128, 128, kOne, kOne, false, false };
	FTexCoordInfo tci;
	ComputeTexCoordInfo(src, Fx(98304), Fx(39322), &tci);
	EXPECT_EQ(86, tci.mRenderWidth); EXPECT_EQ(214, tci.mRenderHeight);
}

// [rc4l] The info maps texture units over its drawn size, rows by its height's scale and columns by its width's.
TEST(TexCoord, TheInfoMapsThroughItsOwnSizesAndScales)
{
	const TexCoordSource src = { 64, 128, 32, 64, kTwo, kHalf, false, false };
	FTexCoordInfo tci;
	ComputeTexCoordInfo(src, kOne, kOne, &tci);
	EXPECT_FLOAT_EQ(0.5f, tci.FloatToTexU(16.f));
	EXPECT_FLOAT_EQ(0.25f, tci.FloatToTexV(16.f));
	EXPECT_EQ(Fx(32 * 65536), tci.RowOffset(kOffset));
	EXPECT_EQ(Fx(8 * 65536), tci.TextureOffset(kOffset));
	EXPECT_EQ(Fx(64), tci.TextureAdjustWidth());
}

// [rc4l] A camera texture is drawn upside down.
TEST(TexCoord, ACameraTextureFlipsItsHeight)
{
	const TexCoordSource src = { 64, 64, 64, 64, kOne, kOne, true, false };
	FTexCoordInfo tci;
	ComputeTexCoordInfo(src, kOne, kOne, &tci);
	EXPECT_EQ(-64, tci.mRenderHeight);
	EXPECT_EQ(Fx(-65536), tci.mScaleY);
}
