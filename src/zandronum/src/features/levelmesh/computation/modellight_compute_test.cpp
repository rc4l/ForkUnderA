// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for modellight_compute: who is lit per pixel, through which link, and what the piece and the lights carry.
#include <gtest/gtest.h>

#include "features/levelmesh/computation/modellight_compute.h"

using namespace zx::levelmesh;

// [Doruk-Aksoy] Each of PutSprite's conditions alone keeps a model off the per-pixel path.
TEST(ModelLight, PerPixelUnlessAnyOfUZDoomsConditionsSaysNot)
{
	EXPECT_TRUE(ComputeModelPerPixelLight(true, false, false, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(false, false, false, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, true, false, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, true, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, true, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, false, false, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, false, true, true, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, false, true, false, true));
}

TEST(ModelLight, RenderRadiusIsTheLargerRadius)
{
	EXPECT_FLOAT_EQ(20.f, ComputeActorRenderRadius(20.f, 0.f));
	EXPECT_FLOAT_EQ(64.f, ComputeActorRenderRadius(20.f, 64.f));
}

// [Doruk-Aksoy] Up to 16 wide a model is lit through its subsector's link; wider, or with no subsector, by every light reaching it.
TEST(ModelLight, ANarrowModelTakesItsSubsectorsLights)
{
	EXPECT_EQ(8, ComputeModelLightLink(16.f, 7));
	EXPECT_EQ(1, ComputeModelLightLink(4.f, 0));
	EXPECT_EQ(0, ComputeModelLightLink(16.5f, 7));
	EXPECT_EQ(0, ComputeModelLightLink(8.f, -1));
}

// [Doruk-Aksoy] A per-pixel model's GPU surface carries its actor, its link and the marker 2; its CPU surface, or any other piece, the CPU's light as before.
TEST(ModelLight, APiecesActorLightWords)
{
	const float cpu[3] = { 0.25f, 0.5f, 0.75f };
	float w[4];
	ComputeActorLightWords(true, true, 41, 9, cpu, true, w);
	EXPECT_FLOAT_EQ(42.f, w[0]);
	EXPECT_FLOAT_EQ(9.f, w[1]);
	EXPECT_FLOAT_EQ(0.f, w[2]);
	EXPECT_FLOAT_EQ(2.f, w[3]);
	ComputeActorLightWords(true, false, 41, 9, cpu, true, w);
	EXPECT_FLOAT_EQ(0.25f, w[0]);
	EXPECT_FLOAT_EQ(0.75f, w[2]);
	EXPECT_FLOAT_EQ(1.f, w[3]);
	ComputeActorLightWords(false, true, 41, 9, cpu, false, w);
	EXPECT_FLOAT_EQ(0.5f, w[1]);
	EXPECT_FLOAT_EQ(0.f, w[3]);
}

TEST(ModelLight, ALightsActorFlagsAreBits)
{
	EXPECT_EQ(0, ComputeLightActorFlags(false, false, false));
	EXPECT_EQ(1, ComputeLightActorFlags(true, false, false));
	EXPECT_EQ(2, ComputeLightActorFlags(false, true, false));
	EXPECT_EQ(4, ComputeLightActorFlags(false, false, true));
	EXPECT_EQ(7, ComputeLightActorFlags(true, true, true));
}

// [Doruk-Aksoy] ShouldLightActor through the carried words: dontlightself skips only the carrier, dontlightothers lights only it, dontlightactors none, and no carrier is no one's.
TEST(ModelLight, TheShaderTakesALightAsShouldLightActorDoes)
{
	EXPECT_TRUE(ComputeModelTakesLight(0, 5, 5));
	EXPECT_FALSE(ComputeModelTakesLight(1, 5, 5));
	EXPECT_TRUE(ComputeModelTakesLight(1, 5, 6));
	EXPECT_TRUE(ComputeModelTakesLight(2, 5, 5));
	EXPECT_FALSE(ComputeModelTakesLight(2, 5, 6));
	EXPECT_FALSE(ComputeModelTakesLight(2, 0, 6));
	EXPECT_TRUE(ComputeModelTakesLight(1, 0, 6));
	EXPECT_FALSE(ComputeModelTakesLight(4, 5, 5));
}
