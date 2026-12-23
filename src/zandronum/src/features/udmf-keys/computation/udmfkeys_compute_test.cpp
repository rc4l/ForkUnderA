// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>
#include "features/udmf-keys/computation/udmfkeys_compute.h"

using namespace zx::udmfkeys;

// [Doruk-Aksoy] A fraction scales the class's health, where the loader once read 0.5 as 0 and spawned a corpse.
TEST(UdmfKeysCompute, APositiveHealthFactorScalesTheClassHealth)
{
	const MapThingHealth half = ComputeMapThingHealth(60, 0.5);
	EXPECT_EQ(30, half.health);
	EXPECT_FALSE(half.dies);
	EXPECT_TRUE(half.ownStart);

	EXPECT_EQ(150, ComputeMapThingHealth(60, 2.5).health);
	EXPECT_EQ(33, ComputeMapThingHealth(100, 0.333).health);	// [Doruk-Aksoy] truncated, as UZDoom's int() does
}

// [Doruk-Aksoy] The default factor of 1 keeps the class's health and no start health of its own.
TEST(UdmfKeysCompute, AFactorOfOneLeavesTheClassHealth)
{
	const MapThingHealth same = ComputeMapThingHealth(60, 1.0);
	EXPECT_EQ(60, same.health);
	EXPECT_FALSE(same.dies);
	EXPECT_FALSE(same.ownStart);
}

// [Doruk-Aksoy] A negative factor is the health itself, its fraction dropped.
TEST(UdmfKeysCompute, ANegativeHealthIsTheHealthItself)
{
	const MapThingHealth fixed = ComputeMapThingHealth(60, -500.0);
	EXPECT_EQ(500, fixed.health);
	EXPECT_FALSE(fixed.dies);
	EXPECT_TRUE(fixed.ownStart);

	EXPECT_EQ(50, ComputeMapThingHealth(60, -50.7).health);
}

// [Doruk-Aksoy] A health of 0 places a corpse.
TEST(UdmfKeysCompute, AZeroHealthDies)
{
	const MapThingHealth dead = ComputeMapThingHealth(60, 0.0);
	EXPECT_EQ(0, dead.health);
	EXPECT_TRUE(dead.dies);
	EXPECT_FALSE(dead.ownStart);
}

// [Doruk-Aksoy] Gravity 0 floats the thing, where the loader once cleared NOGRAVITY and let it fall.
TEST(UdmfKeysCompute, GravityPicksAbsoluteScaleOrFloat)
{
	EXPECT_EQ(GravityMode::Absolute, ComputeMapThingGravityMode(-0.25));
	EXPECT_EQ(GravityMode::Scale, ComputeMapThingGravityMode(0.5));
	EXPECT_EQ(GravityMode::Scale, ComputeMapThingGravityMode(1.0));
	EXPECT_EQ(GravityMode::Float, ComputeMapThingGravityMode(0.0));
}

// [Doruk-Aksoy] frictionfactor is held to 0..1.
TEST(UdmfKeysCompute, FrictionIsHeldToZeroThroughOne)
{
	EXPECT_DOUBLE_EQ(0.0, ComputeUdmfFriction(-0.5));
	EXPECT_DOUBLE_EQ(0.0, ComputeUdmfFriction(0.0));
	EXPECT_DOUBLE_EQ(0.97, ComputeUdmfFriction(0.97));
	EXPECT_DOUBLE_EQ(1.0, ComputeUdmfFriction(1.0));
	EXPECT_DOUBLE_EQ(1.0, ComputeUdmfFriction(3.0));
}

// [Doruk-Aksoy] movefactor never drops under 1/2048.
TEST(UdmfKeysCompute, MoveFactorHasAFloor)
{
	EXPECT_DOUBLE_EQ(1 / 2048., ComputeUdmfMoveFactor(0.0));
	EXPECT_DOUBLE_EQ(1 / 2048., ComputeUdmfMoveFactor(-1.0));
	EXPECT_DOUBLE_EQ(1 / 2048., ComputeUdmfMoveFactor(1 / 2048.));
	EXPECT_DOUBLE_EQ(0.03125, ComputeUdmfMoveFactor(0.03125));
}

// [Doruk-Aksoy] Only a cross of a walking line by something in the air, not standing on a thing, is refused.
TEST(UdmfKeysCompute, AWalkingLineRefusesOnlyAnAirborneCross)
{
	EXPECT_TRUE(ComputeWalkingCrossRefused(true, true, true, false));
	EXPECT_FALSE(ComputeWalkingCrossRefused(true, true, true, true));	// [Doruk-Aksoy] standing on a thing counts as the ground
	EXPECT_FALSE(ComputeWalkingCrossRefused(true, true, false, false));
	EXPECT_FALSE(ComputeWalkingCrossRefused(true, false, true, false));
	EXPECT_FALSE(ComputeWalkingCrossRefused(false, true, true, false));	// [Doruk-Aksoy] a use or an impact is not a cross
}

// [Doruk-Aksoy] A relative part light adds to the side's, which stays relative.
TEST(UdmfKeysCompute, ARelativePartLightAddsToTheSides)
{
	const SidePartLight l = ComputeSidePartLight(16, false, -40, false);
	EXPECT_EQ(-24, l.light);
	EXPECT_FALSE(l.absolute);
}

// [Doruk-Aksoy] On an absolute side the part's light still adds, and the sum is absolute.
TEST(UdmfKeysCompute, APartLightOnAnAbsoluteSideAddsAndIsAbsolute)
{
	const SidePartLight l = ComputeSidePartLight(180, true, 40, false);
	EXPECT_EQ(220, l.light);
	EXPECT_TRUE(l.absolute);
}

// [Doruk-Aksoy] An absolute part leaves the side's light out, on a relative side or an absolute one.
TEST(UdmfKeysCompute, AnAbsolutePartLightStandsAlone)
{
	const SidePartLight relativeSide = ComputeSidePartLight(-32, false, 96, true);
	EXPECT_EQ(96, relativeSide.light);
	EXPECT_TRUE(relativeSide.absolute);
	const SidePartLight absoluteSide = ComputeSidePartLight(200, true, 40, true);
	EXPECT_EQ(40, absoluteSide.light);
	EXPECT_TRUE(absoluteSide.absolute);
}

// [Doruk-Aksoy] With no part light the side's own light and flag come back as they were.
TEST(UdmfKeysCompute, NoPartLightLeavesTheSidesLight)
{
	const SidePartLight l = ComputeSidePartLight(24, false, 0, false);
	EXPECT_EQ(24, l.light);
	EXPECT_FALSE(l.absolute);
}
