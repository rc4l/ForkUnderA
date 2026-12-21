// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/radiusattack_compute.h"

using namespace zx::decorateuzdoom;

TEST(RadiusRules, AnExplosionDamagesPushesAndLifts)
{
	const RadiusRules r = ComputeRadiusRules(kRadfHurtSource, false, false);
	EXPECT_FALSE(r.thrustlessDamage);
	EXPECT_TRUE(r.thrust);
	EXPECT_TRUE(r.zKick);
	EXPECT_FALSE(r.circularDistance || r.circularThrust);
	// [Doruk-Aksoy] A NODMGTHRUST blast still damages but pushes nothing.
	EXPECT_FALSE(ComputeRadiusRules(0, true, false).thrust);
}

TEST(RadiusRules, ThrustOnlyBlastsLiftOnlyWithThrustZ)
{
	const RadiusRules r = ComputeRadiusRules(kRadfNoDamage, true, false);
	EXPECT_TRUE(r.thrust);
	EXPECT_FALSE(r.zKick);
	EXPECT_TRUE(r.blastWhenNoDamage);
	EXPECT_TRUE(ComputeRadiusRules(kRadfNoDamage | kRadfThrustZ, false, false).zKick);
	EXPECT_FALSE(ComputeRadiusRules(kRadfNoDamage | kRadfNoImpactDamage, false, false).blastWhenNoDamage);
	EXPECT_TRUE(ComputeRadiusRules(kRadfNoDamage | kRadfNoImpactDamage | kRadfThrustless, false, false).blastWhenNoDamage);
}

TEST(RadiusRules, ThrustZOverridesTheExplode1Compat)
{
	EXPECT_FALSE(ComputeRadiusRules(0, false, true).zKick);
	EXPECT_TRUE(ComputeRadiusRules(kRadfThrustZ, false, true).zKick);
}

TEST(RadiusRules, ThrustlessDamagesWithoutAnyPush)
{
	const RadiusRules r = ComputeRadiusRules(kRadfThrustless, false, false);
	EXPECT_TRUE(r.thrustlessDamage);
	EXPECT_FALSE(r.thrust);
	EXPECT_FALSE(ComputeRadiusRules(kRadfNoDamage | kRadfThrustless, false, false).thrust);
}

TEST(RadiusRules, CircularFlags)
{
	EXPECT_TRUE(ComputeRadiusRules(kRadfCircular, false, false).circularDistance);
	EXPECT_FALSE(ComputeRadiusRules(kRadfCircular, false, false).circularThrust);
	EXPECT_TRUE(ComputeRadiusRules(kRadfCircularThrust, false, false).circularThrust);
}

TEST(RadiusRules, NoAlliesSparesFriendsButNotTheSource)
{
	EXPECT_TRUE(ComputeRadiusSparesAlly(kRadfNoAllies, true, false));
	EXPECT_FALSE(ComputeRadiusSparesAlly(kRadfNoAllies, true, true));
	EXPECT_FALSE(ComputeRadiusSparesAlly(kRadfNoAllies, false, false));
	EXPECT_FALSE(ComputeRadiusSparesAlly(0, true, false));
}

TEST(RadiusRules, CircularThrustPointsAlongTheVector)
{
	double v[3];
	ASSERT_TRUE(ComputeCircularThrust(3, 0, 4, 10, v));
	EXPECT_DOUBLE_EQ(v[0], 6);
	EXPECT_DOUBLE_EQ(v[1], 0);
	EXPECT_DOUBLE_EQ(v[2], 8);
	EXPECT_FALSE(ComputeCircularThrust(0, 0, 0, 10, v));
}

TEST(RadiusDistance, TheFullDamageDistanceStaysInsideTheReach)
{
	EXPECT_DOUBLE_EQ(0, ComputeRadiusFullDistance(-5, 128));
	EXPECT_DOUBLE_EQ(64.5, ComputeRadiusFullDistance(64.5, 128));
	EXPECT_DOUBLE_EQ(127, ComputeRadiusFullDistance(300, 128));
	// [Doruk-Aksoy] A reach under one unit: UZDoom's clamp lets the lower bound win.
	EXPECT_DOUBLE_EQ(0, ComputeRadiusFullDistance(0, 0.5));
}

TEST(OldRadiusDamage, FallsOffAcrossTheReachAsUZDoomsDoes)
{
	EXPECT_EQ(-1, ComputeOldRadiusDamage(128, 128, 128, 0));
	EXPECT_EQ(128, ComputeOldRadiusDamage(128, 0, 128, 0));
	EXPECT_EQ(64, ComputeOldRadiusDamage(128, 64, 128, 0));
	EXPECT_EQ(127, ComputeOldRadiusDamage(128, 1, 128, 0));
	// [Doruk-Aksoy] A fractional reach takes in what a whole one leaves out.
	EXPECT_EQ(-1, ComputeOldRadiusDamage(100, 64, 64, 0));
	EXPECT_EQ(0, ComputeOldRadiusDamage(100, 64, 64.5, 0));
	EXPECT_EQ(1, ComputeOldRadiusDamage(100, 64, 65, 0));
	// [Doruk-Aksoy] Inside the full-damage distance the whole damage lands.
	EXPECT_EQ(100, ComputeOldRadiusDamage(100, 20, 100, 32));
	EXPECT_EQ(90, ComputeOldRadiusDamage(100, 42, 100, 32));
}
