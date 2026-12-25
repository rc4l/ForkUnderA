// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/testmobjz/computation/testmobjz_compute.h"

#include <gtest/gtest.h>

using namespace zx::testmobjz;

namespace {
// [rc4l] A missile at height 10 overlapping a thing standing 64 high on the floor, which it would stand on.
FMissileThing Blocked()
{
	FMissileThing m;
	m.missileZ = 10;
	m.missileTop = 18;
	m.thingZ = 0;
	m.clipHeight = 64;
	return m;
}
}

TEST(TestMobjZClipHeight, PositivePassHeightUsesTheAttackHeight)
{
	EXPECT_EQ(40, ComputeProjectileClipHeight(32, 40, 56, false));
}

TEST(TestMobjZClipHeight, NegativePassHeightOnlyUnderMissileClip)
{
	EXPECT_EQ(16, ComputeProjectileClipHeight(-16, 40, 80, true));
	EXPECT_EQ(80, ComputeProjectileClipHeight(-16, 40, 80, false));
}

TEST(TestMobjZClipHeight, NoPassHeightUsesTheHeight)
{
	EXPECT_EQ(56, ComputeProjectileClipHeight(0, 40, 56, true));
}

TEST(TestMobjZMissile, AThingInTheWayBlocks)
{
	FMissileThing m = Blocked();
	EXPECT_FALSE(ComputeMissilePassesThing(m));
}

TEST(TestMobjZMissile, EachFlagReasonPasses)
{
	for (bool FMissileThing::*field : { &FMissileThing::nonShootable, &FMissileThing::ghostPassed, &FMissileThing::shooterSpecies,
		&FMissileThing::thruReflect, &FMissileThing::allyPassed, &FMissileThing::ripsThrough })
	{
		FMissileThing m = Blocked();
		m.*field = true;
		EXPECT_TRUE(ComputeMissilePassesThing(m));
	}
}

TEST(TestMobjZMissile, TheShooterIsPassedUnlessHitOwner)
{
	FMissileThing m = Blocked();
	m.isShooter = true;
	EXPECT_TRUE(ComputeMissilePassesThing(m));
	m.hitOwner = true;
	EXPECT_FALSE(ComputeMissilePassesThing(m));
	m.allyPassed = true;
	EXPECT_FALSE(ComputeMissilePassesThing(m));
}

TEST(TestMobjZMissile, AboveTheClipHeightPasses)
{
	FMissileThing m = Blocked();
	m.clipHeight = 8;
	EXPECT_TRUE(ComputeMissilePassesThing(m));
	m.missileZ = 8;
	EXPECT_FALSE(ComputeMissilePassesThing(m));
}

// [MGOOOOOO] A clip height counted down from a reversed player's top starts over its z, and a missile wholly under it passes.
TEST(TestMobjZMissile, UnderTheClipHeightPasses)
{
	FMissileThing m = Blocked();
	m.thingZ = 19;
	EXPECT_TRUE(ComputeMissilePassesThing(m));
	m.thingZ = 18;
	EXPECT_FALSE(ComputeMissilePassesThing(m));
}
