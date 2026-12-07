// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cmath>

#include "features/sprites/computation/spriteshadow_compute.h"
#include "features/sprites/computation/spritestyle_compute.h"

using namespace zx::sprites;

namespace {

SpriteShadowIn Plain(int mode)
{
	SpriteShadowIn in;
	in.mode = mode;
	in.cast = false;
	in.noShadow = false;
	in.monster = false;
	in.player = false;
	in.flatOrWall = false;
	in.blendOp = kOpAdd;
	in.destAlpha = kAlphaInvSrc;
	return in;
}

} // namespace

// [Doruk-Aksoy] By default only a +CASTSPRITESHADOW actor casts, so a mod that never asks for shadows draws none.
TEST(SpriteShadow, ByDefaultOnlyAFlaggedActorCasts)
{
	SpriteShadowIn monster = Plain(kShadowsFlagged);
	monster.monster = true;
	EXPECT_FALSE(ComputeSpriteShadowCast(monster));
	SpriteShadowIn flagged = Plain(kShadowsFlagged);
	flagged.cast = true;
	EXPECT_TRUE(ComputeSpriteShadowCast(flagged));
	flagged.mode = kShadowsOff;
	EXPECT_FALSE(ComputeSpriteShadowCast(flagged)) << "off draws none, flagged or not";
	flagged.mode = 7;
	EXPECT_FALSE(ComputeSpriteShadowCast(flagged)) << "an unknown mode is off";
}

// [Doruk-Aksoy] Always on gives every monster and player one, but not an item, and not one that asks for none.
TEST(SpriteShadow, AlwaysOnCastsForMonstersAndPlayersUnlessRefused)
{
	SpriteShadowIn in = Plain(kShadowsAlways);
	EXPECT_FALSE(ComputeSpriteShadowCast(in)) << "a plain item";
	in.monster = true;
	EXPECT_TRUE(ComputeSpriteShadowCast(in));
	in.noShadow = true;
	EXPECT_FALSE(ComputeSpriteShadowCast(in));
	in.cast = true;
	EXPECT_TRUE(ComputeSpriteShadowCast(in)) << "CASTSPRITESHADOW wins over NOSPRITESHADOW";
	SpriteShadowIn player = Plain(kShadowsAlways);
	player.player = true;
	EXPECT_TRUE(ComputeSpriteShadowCast(player));
}

// [Doruk-Aksoy] An unflagged actor in an odd style casts none under always on, where a flagged one still does.
TEST(SpriteShadow, OnlyPlainOrTranslucentStylesCastUnlessFlagged)
{
	SpriteShadowIn in = Plain(kShadowsAlways);
	in.monster = true;
	in.destAlpha = kAlphaZero;
	EXPECT_TRUE(ComputeSpriteShadowCast(in)) << "solid";
	in.destAlpha = kAlphaOne;
	EXPECT_FALSE(ComputeSpriteShadowCast(in)) << "additive";
	in.cast = true;
	EXPECT_TRUE(ComputeSpriteShadowCast(in)) << "additive but flagged";
	in.cast = false;
	in.destAlpha = kAlphaInvSrc;
	in.blendOp = kOpShadow;
	EXPECT_TRUE(ComputeSpriteShadowCast(in)) << "a fuzzy one drawn as a shadow";
	in.blendOp = kOpRevSub;
	EXPECT_FALSE(ComputeSpriteShadowCast(in)) << "subtract";
}

// [Doruk-Aksoy] A flat or wall sprite never casts, flagged or not, since the shadow's squash does not fit it.
TEST(SpriteShadow, FlatAndWallSpritesNeverCast)
{
	SpriteShadowIn in = Plain(kShadowsAlways);
	in.cast = true;
	in.flatOrWall = true;
	EXPECT_FALSE(ComputeSpriteShadowCast(in));
}

// [Doruk-Aksoy] The distance is three-dimensional, and its edge is inside.
TEST(SpriteShadow, RangeIsThreeDimensionalAndInclusive)
{
	EXPECT_TRUE(ComputeSpriteShadowInRange(900, 1200, 0, 1500));
	EXPECT_FALSE(ComputeSpriteShadowInRange(900, 1200, 1, 1500));
	EXPECT_TRUE(ComputeSpriteShadowInRange(0, 0, -1500, 1500));
	EXPECT_FALSE(ComputeSpriteShadowInRange(0, 0, 1, 0)) << "0 draws none beyond the view itself";
}

// [Doruk-Aksoy] Without a fade height the shadow is the actor's alpha times the cvar's, at any height.
TEST(SpriteShadow, AlphaWithoutFadeIsTheProduct)
{
	EXPECT_FLOAT_EQ(0.5f, ComputeSpriteShadowAlpha(1.f, 0.5f, 0.f, 0.0));
	EXPECT_FLOAT_EQ(0.25f, ComputeSpriteShadowAlpha(0.5f, 0.5f, 0.f, 4000.0));
}

// [Doruk-Aksoy] With one it thins to nothing as the actor rises, never below 0 and, as UZDoom's clamp, never capped above.
TEST(SpriteShadow, AlphaFadesWithHeightAboveTheFloor)
{
	EXPECT_FLOAT_EQ(0.5f, ComputeSpriteShadowAlpha(1.f, 0.5f, 100.f, 0.0));
	EXPECT_FLOAT_EQ(0.25f, ComputeSpriteShadowAlpha(1.f, 0.5f, 100.f, 25.0));
	EXPECT_FLOAT_EQ(0.f, ComputeSpriteShadowAlpha(1.f, 0.5f, 100.f, 80.0));
	EXPECT_FLOAT_EQ(0.6f, ComputeSpriteShadowAlpha(1.f, 0.5f, 100.f, -10.0)) << "below its floor, darker than the cap";
}

// [Doruk-Aksoy] The shadow must land just behind its actor in a back-to-front sort, however far away the pair stands.
TEST(SpriteShadowCompute, ShadowSortsJustBeyondItsActor)
{
	for (float far : { 10.f, 1000.f, 30000.f })
	{
		float x = far, y = 0.f, z = 0.f;
		ComputeSpriteShadowSortPoint(0.f, 0.f, 0.f, x, y, z);
		EXPECT_GT(x * x, far * far);
		EXPECT_NEAR(x - far, kSpriteShadowSortPush, far * 1e-6f + 1e-4f);
	}
	float x = 3.f, y = 4.f, z = 0.f;
	ComputeSpriteShadowSortPoint(0.f, 0.f, 0.f, x, y, z);
	EXPECT_NEAR(std::sqrt(x * x + y * y), 5.f + kSpriteShadowSortPush, 1e-5f);
}

// [Doruk-Aksoy] An actor at the view itself has no beyond, and its shadow stays put rather than taking a NaN.
TEST(SpriteShadowCompute, ShadowAtTheViewStaysPut)
{
	float x = 7.f, y = -2.f, z = 1.f;
	ComputeSpriteShadowSortPoint(7.f, -2.f, 1.f, x, y, z);
	EXPECT_EQ(x, 7.f);
	EXPECT_EQ(y, -2.f);
	EXPECT_EQ(z, 1.f);
}
