// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/vanillatrans_compute.h"

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

TEST(VanillaTransCompute, TheForcedModesIgnoreWhatWasLoaded)
{
	for (int dehacked = 0; dehacked < 2; dehacked++)
		for (int modded = 0; modded < 2; modded++)
		{
			EXPECT_EQ(0, ComputeVanillaTransparency(kVanillaTransZDoom, dehacked != 0, modded != 0));
			EXPECT_EQ(1, ComputeVanillaTransparency(kVanillaTransVanilla, dehacked != 0, modded != 0));
			EXPECT_EQ(-1, ComputeVanillaTransparency(kVanillaTransAuto, dehacked != 0, modded != 0));
		}
}

TEST(VanillaTransCompute, ZDoomPreferredTurnsOpaqueOnlyForAPatchThatReliedOnIt)
{
	EXPECT_EQ(0, ComputeVanillaTransparency(kVanillaTransAutoZDoom, false, true));
	EXPECT_EQ(1, ComputeVanillaTransparency(kVanillaTransAutoZDoom, true, false));
}

TEST(VanillaTransCompute, VanillaPreferredStaysOpaqueUnlessAModRelies)
{
	EXPECT_EQ(1, ComputeVanillaTransparency(kVanillaTransAutoVanilla, true, false));
	EXPECT_EQ(0, ComputeVanillaTransparency(kVanillaTransAutoVanilla, false, true));
}

TEST(VanillaTransCompute, OutOfRangeValuesClampAsUZDoomsDo)
{
	EXPECT_EQ(1, ComputeVanillaTransparency(7, false, false));
	EXPECT_EQ(-1, ComputeVanillaTransparency(-5, false, false));
}

TEST(VanillaTransCompute, ASpriteGoesOpaqueOnlyWithTheFlagAndAMatchingMode)
{
	EXPECT_FALSE(ComputeVanillaSolid(0, true, true));
	EXPECT_FALSE(ComputeVanillaSolid(1, false, true));
	EXPECT_TRUE(ComputeVanillaSolid(1, true, false));
	EXPECT_TRUE(ComputeVanillaSolid(-1, true, true));
	EXPECT_FALSE(ComputeVanillaSolid(-1, true, false));
}

TEST(VanillaTransCompute, TheFirstLumpToDefineAFlaggedClassClaimsIt)
{
	EXPECT_EQ(kTransClaimCore, ComputeTransClaim(kTransClaimNone, true, true));
	EXPECT_EQ(kTransClaimMod, ComputeTransClaim(kTransClaimNone, true, false));
	EXPECT_EQ(kTransClaimNone, ComputeTransClaim(kTransClaimNone, false, true));
	EXPECT_EQ(kTransClaimMod, ComputeTransClaim(kTransClaimMod, true, true));
	EXPECT_EQ(kTransClaimCore, ComputeTransClaim(kTransClaimCore, true, false));
}

TEST(VanillaTransCompute, OnlyAnUnreplacedFlaggedModClassCountsAsModded)
{
	EXPECT_TRUE(ComputeModdedTrans(true, kTransClaimMod, false));
	EXPECT_TRUE(ComputeModdedTrans(true, kTransClaimNone, false));
	EXPECT_FALSE(ComputeModdedTrans(true, kTransClaimCore, false));
	EXPECT_FALSE(ComputeModdedTrans(true, kTransClaimMod, true));
	EXPECT_FALSE(ComputeModdedTrans(false, kTransClaimMod, false));
}

TEST(VanillaTransCompute, APatchedThingKeepingTheFlagUnreplacedCounts)
{
	EXPECT_TRUE(ComputeDehackedTrans(true, false));
	EXPECT_FALSE(ComputeDehackedTrans(true, true));
	EXPECT_FALSE(ComputeDehackedTrans(false, false));
}

TEST(VanillaTransCompute, MBF21sTranslucentBitTreatsZDoomTranslucencyAsOpaque)
{
	EXPECT_TRUE(ComputeDehTranslucentSet(false, 0.5));
	EXPECT_FALSE(ComputeDehTranslucentSet(true, 0.5));
	EXPECT_FALSE(ComputeDehTranslucentSet(false, 1.0));
}

TEST(VanillaTransCompute, MBF21sShadowBitPicksFuzzOrTheStyleTheAlphaImplies)
{
	EXPECT_EQ(kDehStyleOptFuzzy, ComputeDehShadowStyle(true, 1.0));
	EXPECT_EQ(kDehStyleNormal, ComputeDehShadowStyle(false, 1.0));
	EXPECT_EQ(kDehStyleTranslucent, ComputeDehShadowStyle(false, 0.5));
}
