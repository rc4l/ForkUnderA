// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/actorchange_compute.h"

#include <gtest/gtest.h>

using namespace zx::decoratemethods;

TEST(DecorateActorChangeGivenOr, TheUnsetDefaultTakesTheFallback)
{
	EXPECT_DOUBLE_EQ(8, ComputeGivenOr(kUnsetDouble, 8));
	EXPECT_DOUBLE_EQ(3, ComputeGivenOr(3, 8));
	EXPECT_DOUBLE_EQ(0, ComputeGivenOr(0, 8)) << "0 is a speed given";
}

TEST(DecorateActorChangeVel, AlongTheAngle)
{
	const MethodVec3 east = ComputeVelFromAngle(10, 0);
	EXPECT_NEAR(10, east.x, 1e-9);
	EXPECT_NEAR(0, east.y, 1e-9);
	EXPECT_DOUBLE_EQ(0, east.z);
	const MethodVec3 north = ComputeVelFromAngle(4, 90);
	EXPECT_NEAR(0, north.x, 1e-9);
	EXPECT_NEAR(4, north.y, 1e-9);
	const MethodVec3 back = ComputeVelFromAngle(-2, 0);
	EXPECT_NEAR(-2, back.x, 1e-9);
}

TEST(DecorateActorChangeVel3D, PitchDownIsNegativeZ)
{
	const MethodVec3 level = ComputeVel3DFromAngle(10, 90, 0);
	EXPECT_NEAR(0, level.x, 1e-9);
	EXPECT_NEAR(10, level.y, 1e-9);
	EXPECT_NEAR(0, level.z, 1e-9);
	const MethodVec3 down = ComputeVel3DFromAngle(10, 0, 90);
	EXPECT_NEAR(0, down.x, 1e-9);
	EXPECT_NEAR(-10, down.z, 1e-9);
	const MethodVec3 up45 = ComputeVel3DFromAngle(10, 0, -45);
	EXPECT_NEAR(7.0710678, up45.x, 1e-6);
	EXPECT_NEAR(7.0710678, up45.z, 1e-6);
}

TEST(DecorateActorChangeSink, SinksUntilTheHeight)
{
	bool done = true;
	EXPECT_DOUBLE_EQ(4, ComputeSinkFloorClip(0, 56, 4, &done));
	EXPECT_FALSE(done);
	EXPECT_DOUBLE_EQ(58, ComputeSinkFloorClip(54, 56, 4, &done)) << "UZDoom adds the last step whole";
	EXPECT_FALSE(done);
	EXPECT_DOUBLE_EQ(58, ComputeSinkFloorClip(58, 56, 4, &done));
	EXPECT_TRUE(done);
	EXPECT_DOUBLE_EQ(56, ComputeSinkFloorClip(56, 56, 4, &done));
	EXPECT_TRUE(done);
}

TEST(DecorateActorChangeRaise, RaisesToZeroAndStops)
{
	bool done = false;
	EXPECT_DOUBLE_EQ(6, ComputeRaiseFloorClip(10, 4, &done));
	EXPECT_FALSE(done);
	EXPECT_DOUBLE_EQ(0, ComputeRaiseFloorClip(3, 4, &done)) << "clamped at 0";
	EXPECT_TRUE(done);
	EXPECT_DOUBLE_EQ(0, ComputeRaiseFloorClip(4, 4, &done));
	EXPECT_TRUE(done);
	done = false;
	EXPECT_DOUBLE_EQ(0, ComputeRaiseFloorClip(0, 4, &done)) << "nothing to raise";
	EXPECT_TRUE(done);
	done = false;
	EXPECT_DOUBLE_EQ(-2, ComputeRaiseFloorClip(-2, 4, &done)) << "a negative clip is left as it is";
	EXPECT_TRUE(done);
}

TEST(DecorateActorChangeDamage, NeverTheExpressionTag)
{
	EXPECT_EQ(20, ComputeLiteralDamage(20));
	EXPECT_EQ(0, ComputeLiteralDamage(0));
	EXPECT_EQ(-1, ComputeLiteralDamage(-1));
	EXPECT_EQ(0x3FFFFFFF, ComputeLiteralDamage(0x3FFFFFFF));
	EXPECT_EQ(0x3FFFFFFF, ComputeLiteralDamage(0x40000000));
	EXPECT_EQ(0x3FFFFFFF, ComputeLiteralDamage(0x7FFFFFFF));
}

TEST(DecorateActorChangeUnmorph, DueOnceItsTimeCame)
{
	EXPECT_FALSE(ComputeUnmorphDue(0, 100)) << "an untimed morph";
	EXPECT_FALSE(ComputeUnmorphDue(101, 100));
	EXPECT_TRUE(ComputeUnmorphDue(100, 100));
	EXPECT_TRUE(ComputeUnmorphDue(40, 100));
}

TEST(DecorateActorChangeDestroy, SparesPawnsMirrorsAndHeldItems)
{
	EXPECT_TRUE(ComputeDestroyRemoves(false, false, false));
	EXPECT_FALSE(ComputeDestroyRemoves(true, false, false));
	EXPECT_FALSE(ComputeDestroyRemoves(false, true, false));
	EXPECT_FALSE(ComputeDestroyRemoves(false, false, true));
}

TEST(DecorateActorChangeFixed, RoundsToTheNearestStepPast32768)
{
	EXPECT_EQ(65536, ComputeFixedRaw(1));
	EXPECT_EQ(-98304, ComputeFixedRaw(-1.5));
	EXPECT_EQ(1, ComputeFixedRaw(1.4 / 65536));
	EXPECT_EQ(2, ComputeFixedRaw(1.6 / 65536));
	EXPECT_EQ(40000LL * 65536, ComputeFixedRaw(40000)) << "past 16.16's range";
}

TEST(DecorateActorChangeFloorCeiling, KeepsTheSharedFlags)
{
	EXPECT_EQ(15, ComputeFloorCeilingFlags(15));
	EXPECT_EQ(1, ComputeFloorCeilingFlags(1 | 16 | 32 | 256));
	EXPECT_EQ(0, ComputeFloorCeilingFlags(16));
}
