// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstdint>

#include "features/decorate-uzdoom/computation/spritelook_compute.h"

using namespace zx::decorateuzdoom;

TEST(SpriteLook, OnlyAnInterpolatingActorKeepsItsTicStart)
{
	EXPECT_FALSE(ComputeKeepsShownStart(0, 0));
	EXPECT_FALSE(ComputeKeepsShownStart(kRfMaskRotation | kRfDontInterpolate, kRf2AngledRoll));
	EXPECT_TRUE(ComputeKeepsShownStart(kRfInterpolateAngles, 0));
	EXPECT_TRUE(ComputeKeepsShownStart(0, kRf2InterpolateScale));
	EXPECT_TRUE(ComputeKeepsShownStart(0, kRf2InterpolateAlpha));
}

// [Doruk-Aksoy] Each of these makes the tic stream's one-a-tic sprite wrong within the tic or from another view.
TEST(SpriteLook, ViewOrTicDependentLooksAreDerivedEachFrame)
{
	EXPECT_FALSE(ComputeLooksPerFrame(0, 0));
	EXPECT_FALSE(ComputeLooksPerFrame(kRfAbsMaskAngle | kRfAbsMaskPitch, 0));
	const uint32_t flags[] = { kRfMaskRotation, kRfInterpolateAngles, kRfDontInterpolate };
	for (uint32_t f : flags) EXPECT_TRUE(ComputeLooksPerFrame(f, 0));
	const uint32_t flags2[] = { kRf2IsometricSprites, kRf2AngledRoll, kRf2InterpolateScale, kRf2InterpolateAlpha };
	for (uint32_t f : flags2) EXPECT_TRUE(ComputeLooksPerFrame(0, f));
}

TEST(SpriteLook, DeltaAngleTurnsTheShortWayRound)
{
	EXPECT_NEAR(ComputeUzDeltaAngle(10, 30), 20, 1e-6);
	EXPECT_NEAR(ComputeUzDeltaAngle(170, -170), 20, 1e-6);
	EXPECT_NEAR(ComputeUzDeltaAngle(-170, 170), -20, 1e-6);
	// [Doruk-Aksoy] A half turn reads as -180, the BAM's sign bit.
	EXPECT_DOUBLE_EQ(ComputeUzDeltaAngle(0, 180), -180);
	// [Doruk-Aksoy] The result is BAM-rounded, so a sliver below one BAM step rounds to nothing.
	EXPECT_DOUBLE_EQ(ComputeUzDeltaAngle(0, 1e-9), 0);
}

static const VisibleRange kFront = { -45.f, 45.f, -90.f, 90.f };

TEST(SpriteLook, MaskedActorIsSeenOnlyFromWithinItsAngles)
{
	// [Doruk-Aksoy] Facing east (yaw 0), the viewer east of it is straight ahead, the one north of it 90 degrees off.
	EXPECT_TRUE(ComputeInsideVisibleAngles(kFront, 100, 0, 0, 0, 0, false, false));
	EXPECT_FALSE(ComputeInsideVisibleAngles(kFront, 0, 100, 0, 0, 0, false, false));
	// [Doruk-Aksoy] Turned to face north, the north viewer is ahead and the east one is not.
	EXPECT_TRUE(ComputeInsideVisibleAngles(kFront, 0, 100, 0, 90, 0, false, false));
	EXPECT_FALSE(ComputeInsideVisibleAngles(kFront, 100, 0, 0, 90, 0, false, false));
}

TEST(SpriteLook, AbsoluteMaskIgnoresTheActorsOwnTurn)
{
	EXPECT_TRUE(ComputeInsideVisibleAngles(kFront, 100, 0, 0, 90, 0, true, false));
	EXPECT_FALSE(ComputeInsideVisibleAngles(kFront, 0, 100, 0, 0, 0, true, false));
}

TEST(SpriteLook, ReversedRangesAreSwapped)
{
	const VisibleRange reversed = { 45.f, -45.f, 90.f, -90.f };
	EXPECT_TRUE(ComputeInsideVisibleAngles(reversed, 100, 0, 0, 0, 0, false, false));
	EXPECT_FALSE(ComputeInsideVisibleAngles(reversed, 0, 100, 0, 0, 0, false, false));
}

TEST(SpriteLook, PitchRangeHidesItFromAboveAndBelow)
{
	const VisibleRange level = { -180.f, 180.f, -10.f, 10.f };
	EXPECT_TRUE(ComputeInsideVisibleAngles(level, 100, 0, 0, 0, 0, false, false));
	// [Doruk-Aksoy] A viewer high above looks down at it, a pitch of -45 as UZDoom measures it, outside the band.
	EXPECT_FALSE(ComputeInsideVisibleAngles(level, 100, 0, 100, 0, 0, false, false));
	EXPECT_FALSE(ComputeInsideVisibleAngles(level, 100, 0, -100, 0, 0, false, false));
	// [Doruk-Aksoy] The actor's own pitch moves the band unless +ABSMASKPITCH.
	EXPECT_TRUE(ComputeInsideVisibleAngles(level, 100, 0, 100, 0, -45, false, false));
	EXPECT_FALSE(ComputeInsideVisibleAngles(level, 100, 0, 100, 0, -45, false, true));
}

TEST(SpriteLook, DefaultRangesShowItOnlyHeadOn)
{
	// [Doruk-Aksoy] UZDoom's defaults are VisibleAngles 0, 0 and VisiblePitch 0, 0.
	const VisibleRange none = { 0.f, 0.f, 0.f, 0.f };
	EXPECT_TRUE(ComputeInsideVisibleAngles(none, 100, 0, 0, 0, 0, false, false));
	EXPECT_FALSE(ComputeInsideVisibleAngles(none, 100, 1, 0, 0, 0, false, false));
}

TEST(SpriteLook, AnglesInterpolateOnlyUnderTheFlag)
{
	EXPECT_EQ(ComputeShownAngle(0, 0x40000000u, 0x8000, false), 0x40000000u);
	EXPECT_EQ(ComputeShownAngle(0, 0x40000000u, 0x8000, true), 0x20000000u);
	// [Doruk-Aksoy] Across the seam it keeps going forward rather than sweeping back round.
	EXPECT_EQ(ComputeShownAngle(0xF0000000u, 0x10000000u, 0x8000, true), 0u);
}

TEST(SpriteLook, ScaleAndAlphaBlendOnlyUnderTheFlag)
{
	EXPECT_EQ(ComputeShownFixed(0x10000, 0x20000, 0x8000, false), 0x20000);
	EXPECT_EQ(ComputeShownFixed(0x10000, 0x20000, 0x8000, true), 0x18000);
	EXPECT_EQ(ComputeShownFixed(0x20000, 0x10000, 0x4000, true), 0x1C000);
	EXPECT_EQ(ComputeShownFixed(0x10000, 0x20000, 0, true), 0x10000);
	EXPECT_EQ(ComputeShownFixed(0x10000, 0x20000, 0x10000, true), 0x20000);
}

TEST(SpriteLook, DontInterpolateDrawsAtTheTicsEnd)
{
	EXPECT_EQ(ComputePositionFrac(0x4000, false), 0x4000);
	EXPECT_EQ(ComputePositionFrac(0x4000, true), 0x10000);
}

TEST(SpriteLook, LightLevelOverridesOrAddsToTheSectors)
{
	// [Doruk-Aksoy] The default -1 leaves the sector's light.
	EXPECT_EQ(ComputeActorLightLevel(96, -1, false), 96);
	EXPECT_EQ(ComputeActorLightLevel(96, 255, false), 255);
	EXPECT_EQ(ComputeActorLightLevel(96, 0, false), 0);
	EXPECT_EQ(ComputeActorLightLevel(96, 64, true), 160);
	// [Doruk-Aksoy] UZDoom adds the default -1 too.
	EXPECT_EQ(ComputeActorLightLevel(96, -1, true), 95);
}

// [Kaori-Chani] A sprite shown at pitch 1, scale 2 by 3 and alpha 4, which kept 5, 6 by 7 and 8.
static ShownStartsIn KeptStarts(uint32_t renderflags, uint32_t renderflags2)
{
	ShownStartsIn in;
	in.renderflags = renderflags;
	in.renderflags2 = renderflags2;
	in.keptThisTic = true;
	in.pitch = 1; in.scaleX = 2; in.scaleY = 3; in.alpha = 4;
	in.keptPitch = 5; in.keptScaleX = 6; in.keptScaleY = 7; in.keptAlpha = 8;
	return in;
}

static void ExpectStarts(const ShownStarts &s, int64_t pitch, int64_t scaleX, int64_t scaleY,
	int64_t alpha)
{
	EXPECT_EQ(pitch, s.pitch);
	EXPECT_EQ(scaleX, s.scaleX);
	EXPECT_EQ(scaleY, s.scaleY);
	EXPECT_EQ(alpha, s.alpha);
}

TEST(SpriteLook, EachValueStartsWhereItsFlagKeptIt)
{
	ExpectStarts(ComputeShownStarts(KeptStarts(0, 0)), 1, 2, 3, 4);
	ExpectStarts(ComputeShownStarts(KeptStarts(kRfInterpolateAngles, 0)), 5, 2, 3, 4);
	ExpectStarts(ComputeShownStarts(KeptStarts(0, kRf2InterpolateScale)), 1, 6, 7, 4);
	ExpectStarts(ComputeShownStarts(KeptStarts(0, kRf2InterpolateAlpha)), 1, 2, 3, 8);
	ExpectStarts(ComputeShownStarts(KeptStarts(kRfInterpolateAngles,
		kRf2InterpolateScale | kRf2InterpolateAlpha)), 5, 6, 7, 8);
}

// [Kaori-Chani] Starts kept on an earlier tic, as a mirror that never ticks holds, are not read.
TEST(SpriteLook, StartsNotKeptThisTicAreTheShownValues)
{
	ShownStartsIn in = KeptStarts(kRfInterpolateAngles,
		kRf2InterpolateScale | kRf2InterpolateAlpha);
	in.keptThisTic = false;
	ExpectStarts(ComputeShownStarts(in), 1, 2, 3, 4);
}

TEST(SpriteLook, APlayersScaleAndAViewsAlphaNeverBlend)
{
	ShownStartsIn in = KeptStarts(0, kRf2InterpolateScale | kRf2InterpolateAlpha);
	in.isPlayer = true;
	ExpectStarts(ComputeShownStarts(in), 1, 2, 3, 8);
	in.isPlayer = false;
	in.ownAlpha = false;
	ExpectStarts(ComputeShownStarts(in), 1, 6, 7, 4);
}
