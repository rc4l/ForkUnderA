// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "physicsprops_compute.h"

#include <cstdint>
#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

static const int64_t ONE = 65536;

TEST(PhysicsProps, BobPositionAtFactorOneIsThePhasePlusTheTic)
{
	EXPECT_EQ(ComputeBobPosition(5, 10, ONE), 15 * ONE);
	EXPECT_EQ(ComputeBobPosition(0, 0, ONE), 0);
}

TEST(PhysicsProps, BobPositionScalesOnlyTheMapsTicByTheFactor)
{
	EXPECT_EQ(ComputeBobPosition(4, 10, ONE / 2), 9 * ONE);
	EXPECT_EQ(ComputeBobPosition(4, 10, 3 * ONE), 34 * ONE);
}

TEST(PhysicsProps, BobPositionHoldsALongMapsTicWithoutWrapping)
{
	EXPECT_EQ(ComputeBobPosition(63, 2000000000, 2 * ONE), (63 + 4000000000LL) * ONE);
}

TEST(PhysicsProps, BobStrengthScalesTheOffset)
{
	EXPECT_EQ(ComputeBobStrength(8 * ONE, ONE), 8 * ONE);
	EXPECT_EQ(ComputeBobStrength(8 * ONE, ONE / 2), 4 * ONE);
	EXPECT_EQ(ComputeBobStrength(-8 * ONE, 2 * ONE), -16 * ONE);
	EXPECT_EQ(ComputeBobStrength(8 * ONE, 0), 0);
}

TEST(PhysicsProps, WaterClimbOffOnlyAtZero)
{
	EXPECT_TRUE(ComputeWaterClimbs(7 * ONE / 2));
	EXPECT_TRUE(ComputeWaterClimbs(-ONE));
	EXPECT_FALSE(ComputeWaterClimbs(0));
}

TEST(PhysicsProps, DropAmmoFactorMultipliesTheSkillsFactor)
{
	EXPECT_EQ(ComputeDropAmmoFactor(ONE / 2, ONE), ONE / 2);
	EXPECT_EQ(ComputeDropAmmoFactor(ONE, 4 * ONE / 5), 4 * ONE / 5);
	EXPECT_EQ(ComputeDropAmmoFactor(2 * ONE, ONE / 2), ONE);
}

TEST(PhysicsProps, ViewBobAngleAtTwentyIsTheStockStep)
{
	for (int time : {0, 1, 7, 20, 35, 1000, 65535})
		EXPECT_EQ(ComputeViewBobAngle(time, 20 * ONE), ((time << 13) / 20) & 8191) << time;
}

TEST(PhysicsProps, ViewBobAngleRunsFasterAtALowerSpeed)
{
	EXPECT_EQ(ComputeViewBobAngle(10, 10 * ONE), (10 << 13) / 10 & 8191);
	EXPECT_EQ(ComputeViewBobAngle(10, 40 * ONE), (10 << 13) / 40);
	EXPECT_EQ(ComputeViewBobAngle(5, 3 * ONE / 2), 2730);
}

TEST(PhysicsProps, ViewBobAngleWrapsTheMapsTicAndStaysStillAtNoSpeed)
{
	EXPECT_EQ(ComputeViewBobAngle(65536 + 5, 20 * ONE), ComputeViewBobAngle(5, 20 * ONE));
	EXPECT_EQ(ComputeViewBobAngle(100, 0), 0);
	EXPECT_EQ(ComputeViewBobAngle(100, -ONE), 0);
}

TEST(PhysicsProps, ViewBobHeightScalesWithinZeroToOneAndAHalf)
{
	EXPECT_EQ(ComputeViewBobHeight(8 * ONE, ONE), 8 * ONE);
	EXPECT_EQ(ComputeViewBobHeight(8 * ONE, ONE / 2), 4 * ONE);
	EXPECT_EQ(ComputeViewBobHeight(8 * ONE, 0), 0);
	EXPECT_EQ(ComputeViewBobHeight(8 * ONE, 3 * ONE), 12 * ONE);
	EXPECT_EQ(ComputeViewBobHeight(-8 * ONE, -ONE), 0);
}

TEST(PhysicsProps, WeaponScaleYKeepsDoomsAspectExact)
{
	EXPECT_EQ(ComputeWeaponScaleY(ONE * 6 / 5), 1.2f);
	EXPECT_NEAR(ComputeWeaponScaleY(ONE * 12 / 5), 2.4f, 1e-4f);
	EXPECT_EQ(ComputeWeaponScaleY(ONE / 2), 0.5f);
}

TEST(PhysicsProps, LookAdjustTakesFovScaleThenLookScaleEachOnlyWhenPositive)
{
	EXPECT_EQ(ComputeLookAdjust(1000, true, 0.f, 0.f), 1000);
	EXPECT_EQ(ComputeLookAdjust(1000, true, 0.5f, 0.f), 500);
	EXPECT_EQ(ComputeLookAdjust(1000, true, 0.f, 0.25f), 250);
	EXPECT_EQ(ComputeLookAdjust(1000, true, 0.5f, 0.25f), 125);
	EXPECT_EQ(ComputeLookAdjust(1000, true, -1.f, -1.f), 1000);
	EXPECT_EQ(ComputeLookAdjust(1000, false, 0.5f, 0.25f), 1000);
	EXPECT_EQ(ComputeLookAdjust(-999, true, 0.5f, 0.5f), -249);
}
