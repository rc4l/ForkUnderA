// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/decorateprops_compute.h"
#include "features/mbf21/computation/dehacked_fields_compute.h"

using namespace zx::decorateuzdoom;

TEST(DecorateProps, GroupZeroIsNoGroup)
{
	int stored = 99;
	EXPECT_TRUE(ComputeDecorateGroupStored(kInfightingGroup, 0, &stored));
	EXPECT_EQ(stored, 0);
	EXPECT_TRUE(ComputeDecorateGroupStored(kProjectileGroup, 0, &stored));
	EXPECT_EQ(stored, 0);
	EXPECT_TRUE(ComputeDecorateGroupStored(kSplashGroup, 0, &stored));
	EXPECT_EQ(stored, 0);
}

TEST(DecorateProps, PositiveGroupsMatchDehacked)
{
	int stored = 0;
	EXPECT_TRUE(ComputeDecorateGroupStored(kInfightingGroup, 3, &stored));
	EXPECT_EQ(stored, zx::mbf21::ComputeDehGroupStored(3, false));
	EXPECT_TRUE(ComputeDecorateGroupStored(kProjectileGroup, 3, &stored));
	EXPECT_EQ(stored, zx::mbf21::ComputeDehGroupStored(3, true));
	EXPECT_TRUE(ComputeDecorateGroupStored(kSplashGroup, 3, &stored));
	EXPECT_EQ(stored, 3);
}

TEST(DecorateProps, ProjectileMinusOneIsGroupless)
{
	int stored = 0;
	EXPECT_TRUE(ComputeDecorateGroupStored(kProjectileGroup, -1, &stored));
	EXPECT_EQ(stored, zx::mbf21::PG_GROUPLESS);
}

TEST(DecorateProps, NegativeGroupsAreRefused)
{
	int stored = 7;
	EXPECT_FALSE(ComputeDecorateGroupStored(kInfightingGroup, -1, &stored));
	EXPECT_FALSE(ComputeDecorateGroupStored(kSplashGroup, -1, &stored));
	EXPECT_FALSE(ComputeDecorateGroupStored(kProjectileGroup, -2, &stored));
	EXPECT_EQ(stored, 7);
}

TEST(DecorateProps, RespawnTics)
{
	EXPECT_EQ(ComputeRespawnTics(420, 0, 35), 420);
	EXPECT_EQ(ComputeRespawnTics(420, 100, 35), 100);
	EXPECT_EQ(ComputeRespawnTics(420, -3, 35), 105);
}

TEST(DecorateProps, SelfDamage)
{
	EXPECT_EQ(ComputeSelfDamage(100, 0.5, false), 50);
	EXPECT_EQ(ComputeSelfDamage(7, 0.5, false), 3);
	EXPECT_EQ(ComputeSelfDamage(100, 0, false), 0);
	EXPECT_EQ(ComputeSelfDamage(1000000, 0.5, true), 1000000);
}

TEST(DecorateProps, DistanceCheckHidesAtOrPastItsDistanceInThreeDimensions)
{
	EXPECT_FALSE(ComputeDistanceCheckHides(300, 0, 0, 512));
	EXPECT_TRUE(ComputeDistanceCheckHides(512, 0, 0, 512));
	EXPECT_TRUE(ComputeDistanceCheckHides(400, 300, 200, 512));
	EXPECT_FALSE(ComputeDistanceCheckHides(400, 300, 0, 512));
}

TEST(DecorateProps, DistanceCheckOfZeroHidesAndANegativeOneNever)
{
	EXPECT_TRUE(ComputeDistanceCheckHides(0, 0, 0, 0));
	EXPECT_FALSE(ComputeDistanceCheckHides(1e9, 0, 0, -1));
}

TEST(DecorateProps, OurRenderersHaveUZDoomsHardwareFeaturesAndVoxelsWhileDrawn)
{
	const uint32_t caps = ComputeRendererCaps(false);
	EXPECT_EQ(caps, 0xDDFu);
	EXPECT_EQ(caps & (kRffUnclippedTex | kRffColormap | kRffVoxels), 0u);
	EXPECT_EQ(ComputeRendererCaps(true), caps | kRffVoxels);
	EXPECT_STREQ(kRenderFeatureNames[0], "Flat Sprites");
	EXPECT_STREQ(kRenderFeatureNames[kRenderFeatureCount - 1], "Voxels");
}

TEST(DecorateProps, RenderFeaturesHideWhatRequiresAMissingOneOrHidesFromAPresentOne)
{
	const uint32_t caps = ComputeRendererCaps(false);
	EXPECT_FALSE(ComputeRenderFeatureHidden(0, 0, caps, false));
	EXPECT_FALSE(ComputeRenderFeatureHidden(kRffModels | kRffTrueColor, 0, caps, false));
	EXPECT_TRUE(ComputeRenderFeatureHidden(kRffColormap, 0, caps, false));
	EXPECT_FALSE(ComputeRenderFeatureHidden(kRffColormap, 0, caps, true));
	EXPECT_TRUE(ComputeRenderFeatureHidden(0, kRffPolygonal, caps, false));
	EXPECT_TRUE(ComputeRenderFeatureHidden(0, kRffPolygonal, caps, true));
	EXPECT_FALSE(ComputeRenderFeatureHidden(0, kRffUnclippedTex, caps, false));
}
