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
