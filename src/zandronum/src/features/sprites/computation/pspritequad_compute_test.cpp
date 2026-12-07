// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/sprites/computation/pspritequad_compute.h"

#include <gtest/gtest.h>

using namespace zx::sprites;

namespace {

// [rc4l] A 64 by 32 frame at the origin on a 320x200 4:3 view filling the screen.
PSpriteQuadIn Plain()
{
	PSpriteQuadIn in = {};
	in.rectWidth = 64; in.rectHeight = 32;
	in.scaleX = in.scaleY = 1;
	in.viewWidth = 320; in.viewHeight = 200;
	in.widescreenRatio = 4.f / 3.f;
	in.screenWidth = 320; in.screenHeight = 200;
	return in;
}

} // namespace

TEST(PSpriteQuad, AFrameLandsAtItsOffsetOnA43View)
{
	PSpriteQuad q;
	ASSERT_TRUE(ComputePSpriteQuad(Plain(), q));
	EXPECT_FLOAT_EQ(q.x1, 0.f); EXPECT_FLOAT_EQ(q.x2, 64.f);
	EXPECT_FLOAT_EQ(q.y1, 0.f); EXPECT_FLOAT_EQ(q.y2, 33.f);   // [rc4l] DrawPSprite's extra row
}

TEST(PSpriteQuad, AWideScreenNarrowsTheWeaponAndATallOneKeepsItWhole)
{
	PSpriteQuadIn in = Plain();
	in.viewWidth = 640; in.widescreenRatio = 16.f / 9.f;
	PSpriteQuad q;
	ASSERT_TRUE(ComputePSpriteQuad(in, q));
	EXPECT_FLOAT_EQ(q.x2 - q.x1, 64.f * 1.5f);
	in.tallerThanWide = true;
	ASSERT_TRUE(ComputePSpriteQuad(in, q));
	EXPECT_FLOAT_EQ(q.x2 - q.x1, 128.f);
}

TEST(PSpriteQuad, TheWindowAndYAdjustMoveItAndTheScaleLeavesTheRectangle)
{
	PSpriteQuadIn in = Plain();
	in.windowX = 8; in.windowY = 4; in.yAdjust = 10; in.scaleY = 2;
	PSpriteQuad q;
	ASSERT_TRUE(ComputePSpriteQuad(in, q));
	EXPECT_FLOAT_EQ(q.x1, 8.f);
	EXPECT_FLOAT_EQ(q.y1, 14.f);
	EXPECT_FLOAT_EQ(q.y2, 14.f + 32.f + 1.f) << "the scale is the corners' (ComputePSpriteCorners), as UZDoom";
	EXPECT_FLOAT_EQ(q.unitX, 1.f);
	EXPECT_FLOAT_EQ(q.unitY, 1.f);
}

TEST(PSpriteQuad, AFrameOffTheViewIsStillPlaced)
{
	PSpriteQuadIn in = Plain();
	PSpriteQuad q;
	in.sx = 1000;
	ASSERT_TRUE(ComputePSpriteQuad(in, q)) << "its corners could be moved back in, as UZDoom's";
	EXPECT_FLOAT_EQ(q.x1, 1000.f);
	in.sx = -1000;
	ASSERT_TRUE(ComputePSpriteQuad(in, q));
	EXPECT_FLOAT_EQ(q.x2, -936.f);
}

TEST(PSpriteQuad, AMirroredLayerReflectsAboutTheViewsMiddle)
{
	PSpriteQuadIn in = Plain();
	in.mirror = true;
	PSpriteQuad q;
	ASSERT_TRUE(ComputePSpriteQuad(in, q));
	EXPECT_FLOAT_EQ(q.x1, 256.f); EXPECT_FLOAT_EQ(q.x2, 320.f);
}

TEST(PSpriteQuad, WeaponLight)
{
	EXPECT_EQ(ComputeSoftWeaponLight(255), 255);
	EXPECT_EQ(ComputeSoftWeaponLight(0), 0);
	EXPECT_EQ(ComputeSoftWeaponLight(100), 162);
	EXPECT_EQ(ComputeBrightenedWeaponLight(90, true, 3), 145);
	EXPECT_EQ(ComputeBrightenedWeaponLight(90, true, 8), 90);
	EXPECT_EQ(ComputeBrightenedWeaponLight(90, false, 3), 90);
}

TEST(PSpriteQuad, AWeaponsBaseScaleStretchesItsLayersAboutTheViewsMiddle)
{
	PSpriteQuadIn in = Plain();
	in.sx = 128;
	PSpriteQuad plain, wide;
	ASSERT_TRUE(ComputePSpriteQuad(in, plain));
	in.baseScaleX = 2.0f;
	in.baseScaleY = 2.4f;
	ASSERT_TRUE(ComputePSpriteQuad(in, wide));
	EXPECT_FLOAT_EQ(wide.x2 - wide.x1, 2 * (plain.x2 - plain.x1));
	EXPECT_FLOAT_EQ(wide.x1 - 160, 2 * (plain.x1 - 160));
	EXPECT_FLOAT_EQ(wide.y2 - 1 - wide.y1, 2 * (plain.y2 - 1 - plain.y1));
}

TEST(PSpriteQuad, AWeaponsScaleYKeepsAFrameOnTheViewsBottomThere)
{
	PSpriteQuadIn in = Plain();
	in.rectTop = 168;   // [Doruk-Aksoy] a 32 tall frame whose bottom row sits on the 320x200 view's bottom
	PSpriteQuad plain, tall;
	ASSERT_TRUE(ComputePSpriteQuad(in, plain));
	EXPECT_FLOAT_EQ(plain.y2 - 1, 200.f);
	in.baseScaleY = 2.4f;
	ASSERT_TRUE(ComputePSpriteQuad(in, tall));
	EXPECT_FLOAT_EQ(tall.y2 - 1, 200.f);
	EXPECT_FLOAT_EQ(tall.y1, 200.f - 64.f);
}

TEST(PSpriteQuad, AWeaponScaleYOfZeroDrawsNothing)
{
	PSpriteQuadIn in = Plain();
	in.baseScaleY = 0;
	PSpriteQuad q;
	EXPECT_FALSE(ComputePSpriteQuad(in, q));
}

TEST(PSpriteQuad, TheDefaultBaseScaleIsDoomsAspect)
{
	const PSpriteQuadIn in = {};
	EXPECT_FLOAT_EQ(in.baseScaleX, 1.0f);
	EXPECT_FLOAT_EQ(in.baseScaleY, 1.2f);
}

namespace {

PSpriteCorners CornersOf(const PSpriteQuadIn &in, const PSpriteTransform &t, bool *drawn = nullptr)
{
	PSpriteQuad q;
	EXPECT_TRUE(ComputePSpriteQuad(in, q));
	PSpriteCorners c;
	const bool d = ComputePSpriteCorners(in, q, t, c);
	if (drawn != nullptr) *drawn = d;
	return c;
}

} // namespace

TEST(PSpriteCorners, AnUntouchedLayerKeepsItsRectangle)
{
	bool drawn = false;
	const PSpriteCorners c = CornersOf(Plain(), PSpriteTransform(), &drawn);
	EXPECT_TRUE(drawn);
	EXPECT_FLOAT_EQ(c.x[0], 0.f); EXPECT_FLOAT_EQ(c.y[0], 0.f);
	EXPECT_FLOAT_EQ(c.x[1], 0.f); EXPECT_FLOAT_EQ(c.y[1], 33.f);
	EXPECT_FLOAT_EQ(c.x[2], 64.f); EXPECT_FLOAT_EQ(c.y[2], 0.f);
	EXPECT_FLOAT_EQ(c.x[3], 64.f); EXPECT_FLOAT_EQ(c.y[3], 33.f);
	EXPECT_TRUE(ComputePSpriteCornersUpright(c));
}

TEST(PSpriteCorners, AScaleStretchesAboutTheTopLeftByDefault)
{
	PSpriteQuadIn in = Plain();
	in.sx = 10; in.scaleX = 2; in.scaleY = 3;
	const PSpriteCorners c = CornersOf(in, PSpriteTransform());
	EXPECT_FLOAT_EQ(c.x[0], 10.f); EXPECT_FLOAT_EQ(c.y[0], 0.f);
	EXPECT_FLOAT_EQ(c.x[3], 10.f + 128.f); EXPECT_FLOAT_EQ(c.y[3], 99.f);
}

TEST(PSpriteCorners, ARotationTurnsAboutAPercentPivot)
{
	PSpriteTransform t;
	t.pivotPercent = true; t.pivotX = 0.5f; t.pivotY = 0.5f; t.rotation = 90;
	const PSpriteCorners c = CornersOf(Plain(), t);
	EXPECT_NEAR(c.x[0], 15.5f, 1e-4); EXPECT_NEAR(c.y[0], 48.5f, 1e-4);
	EXPECT_NEAR(c.x[3], 48.5f, 1e-4); EXPECT_NEAR(c.y[3], -15.5f, 1e-4);
	EXPECT_FALSE(ComputePSpriteCornersUpright(c));
}

TEST(PSpriteCorners, APixelPivotAndAlignedCornerMoveTheCentre)
{
	PSpriteQuadIn in = Plain();
	in.scaleX = in.scaleY = 2;
	PSpriteTransform t;
	t.pivotX = 10; t.pivotY = 3;
	PSpriteCorners c = CornersOf(in, t);
	EXPECT_FLOAT_EQ(c.x[0], -10.f) << "10 pixels in, so the left edge moves out by 10";
	EXPECT_FLOAT_EQ(c.y[0], -3.f);
	t.pivotX = t.pivotY = 0; t.hAlign = 2; t.vAlign = 1;
	c = CornersOf(in, t);
	EXPECT_FLOAT_EQ(c.x[2], 64.f) << "the right edge holds";
	EXPECT_FLOAT_EQ(c.y[0], 16.5f - 33.f);
	t.hAlign = 1; t.vAlign = 2;
	c = CornersOf(in, t);
	EXPECT_FLOAT_EQ(c.x[0], 32.f - 64.f);
	EXPECT_FLOAT_EQ(c.y[1], 33.f) << "the bottom holds";
}

TEST(PSpriteCorners, CornerShiftsMoveOneCornerInScreenUnits)
{
	PSpriteQuadIn in = Plain();
	in.viewWidth = 640; in.viewHeight = 400; in.screenWidth = 640; in.screenHeight = 400;
	PSpriteTransform t;
	t.coordX[3] = 5; t.coordY[3] = 2;
	const PSpriteCorners c = CornersOf(in, t);
	EXPECT_FLOAT_EQ(c.x[3], 128.f + 10.f);
	EXPECT_FLOAT_EQ(c.y[3], 65.f + 4.f);
	EXPECT_FLOAT_EQ(c.x[0], 0.f);
	EXPECT_FALSE(ComputePSpriteCornersUpright(c));
}

TEST(PSpriteCorners, AFlipTurnsTheShiftsPivotAndRotationRound)
{
	PSpriteTransform t;
	t.flip = true; t.coordX[0] = 4; t.pivotPercent = true; t.pivotX = 0.25f;
	PSpriteQuadIn in = Plain();
	in.scaleX = 2;
	const PSpriteCorners c = CornersOf(in, t);
	EXPECT_FLOAT_EQ(c.x[1], 48.f - 2 * 48.f) << "the right edge less a quarter is the centre";
	EXPECT_FLOAT_EQ(c.x[0], 48.f + 2 * (-4.f - 48.f)) << "the corner's shift runs left";
	t.rotation = 90; t.coordX[0] = 0; in.scaleX = 1; t.pivotX = 0;
	const PSpriteCorners r = CornersOf(in, t);
	EXPECT_NEAR(r.x[2], 64.f, 1e-4) << "turned the other way about the top right";
	EXPECT_NEAR(r.y[0], -64.f, 1e-4);
}

TEST(PSpriteCorners, AZeroScaleDrawsNothing)
{
	PSpriteQuadIn in = Plain();
	bool drawn = true;
	in.scaleX = 0;
	CornersOf(in, PSpriteTransform(), &drawn);
	EXPECT_FALSE(drawn);
	in.scaleX = 1; in.scaleY = 0;
	CornersOf(in, PSpriteTransform(), &drawn);
	EXPECT_FALSE(drawn);
	in.scaleX = 0; in.scaleY = 0;
	PSpriteTransform t;
	t.rotation = 10;
	CornersOf(in, t, &drawn);
	EXPECT_FALSE(drawn);
	CornersOf(in, PSpriteTransform(), &drawn);
	EXPECT_FALSE(drawn) << "with no turn and no scale the shifted rectangle is left as it is";
}

TEST(PSpriteCorners, UprightNeedsBothSidesAndBothEdgesLevel)
{
	PSpriteCorners c = { { 0, 0, 5, 5 }, { 0, 9, 0, 9 } };
	EXPECT_TRUE(ComputePSpriteCornersUpright(c));
	c.x[1] = 1;
	EXPECT_FALSE(ComputePSpriteCornersUpright(c));
	c.x[1] = 0; c.x[3] = 6;
	EXPECT_FALSE(ComputePSpriteCornersUpright(c));
	c.x[3] = 5; c.y[2] = 1;
	EXPECT_FALSE(ComputePSpriteCornersUpright(c));
	c.y[2] = 0; c.y[3] = 8;
	EXPECT_FALSE(ComputePSpriteCornersUpright(c));
}

TEST(PSpriteCornerStep, EasesFromWhatTheLastTicDrew)
{
	PSpriteCornerHistory h;
	const PSpriteCorners a = { { 0, 0, 10, 10 }, { 0, 10, 0, 10 } };
	const PSpriteCorners b = { { 20, 20, 30, 30 }, { 0, 10, 0, 10 } };
	PSpriteCorners out;
	ComputePSpriteCornerStep(h, 5, a, true, 0.5f, out);
	EXPECT_FLOAT_EQ(out.x[0], 0.f) << "the first frame has nothing to ease from";
	ComputePSpriteCornerStep(h, 5, b, true, 0.5f, out);
	EXPECT_FLOAT_EQ(out.x[0], 10.f) << "within a tic it eases from the frame before the tic";
	ComputePSpriteCornerStep(h, 6, b, true, 0.25f, out);
	EXPECT_FLOAT_EQ(out.x[0], 20.f) << "a new tic eases from what the last tic drew last";
	ComputePSpriteCornerStep(h, 7, a, false, 0.5f, out);
	EXPECT_FLOAT_EQ(out.x[0], 0.f) << "without interpolation it is the corners as they are";
	ComputePSpriteCornerStep(h, 9, b, true, 0.5f, out);
	EXPECT_FLOAT_EQ(out.x[0], 20.f) << "a layer gone for a tic starts over";
	ComputePSpriteCornerStep(h, 2, a, true, 0.5f, out);
	EXPECT_FLOAT_EQ(out.x[0], 0.f) << "so does a new level's count";
}
