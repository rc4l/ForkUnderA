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
