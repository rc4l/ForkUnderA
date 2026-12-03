// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/corpse-slide/computation/corpseslide_compute.h"

#include <gtest/gtest.h>

using namespace zx::corpseslide;

// [Doruk-Aksoy] Only a falling corpse at rest and hanging over a lower floor, with the setting on and off a client.
TEST(CorpseSlide, OnlyAHangingCorpseIsTipped)
{
	EXPECT_TRUE(ComputeTorqueApplies(true, false, true, false, true, 16, 0));
	EXPECT_FALSE(ComputeTorqueApplies(false, false, true, false, true, 16, 0));
	EXPECT_FALSE(ComputeTorqueApplies(true, true, true, false, true, 16, 0));
	EXPECT_FALSE(ComputeTorqueApplies(true, false, false, false, true, 16, 0));
	EXPECT_FALSE(ComputeTorqueApplies(true, false, true, true, true, 16, 0));
	EXPECT_FALSE(ComputeTorqueApplies(true, false, true, false, false, 16, 0));
	EXPECT_FALSE(ComputeTorqueApplies(true, false, true, false, true, 16, 16));
}

// [Doruk-Aksoy] A line running north: a centre east of it is on its front (negative), west on its back, each coordinate in whole units rounded down.
TEST(CorpseSlide, TheLeverSaysTheSide)
{
	EXPECT_EQ(-512, ComputeTorqueLever(0, 0, 0, 64, 8, 10));
	EXPECT_EQ(512, ComputeTorqueLever(0, 0, 0, 64, -8, 10));
	EXPECT_EQ(-448, ComputeTorqueLever(0, 0, 0, 64, 7.9, 10));
	EXPECT_EQ(64, ComputeTorqueLever(0, 0, 0, 64, -0.5, 10));
}

// [Doruk-Aksoy] The centre's own side must be below it and the other side hold it up.
TEST(CorpseSlide, ItFallsTowardTheLowerSideItHangsOver)
{
	EXPECT_TRUE(ComputeTorqueFalls(-1, 0, 16, 16));
	EXPECT_FALSE(ComputeTorqueFalls(-1, 16, 16, 16));
	EXPECT_FALSE(ComputeTorqueFalls(-1, 0, 8, 16));
	EXPECT_TRUE(ComputeTorqueFalls(1, 16, 0, 16));
	EXPECT_TRUE(ComputeTorqueFalls(0, 16, 0, 16));
	EXPECT_FALSE(ComputeTorqueFalls(1, 16, 32, 16));
	EXPECT_FALSE(ComputeTorqueFalls(1, 8, 0, 16));
}

// [Doruk-Aksoy] Eight units east of a north line, at full strength: half a unit a tic further east.
TEST(CorpseSlide, APushIsAwayFromTheLine)
{
	const Push p = ComputeTorquePush(-512, 0, 64, 0);
	EXPECT_DOUBLE_EQ(0.5, p.vx);
	EXPECT_DOUBLE_EQ(0, p.vy);
	EXPECT_EQ(0, p.gear);
	const Push slower = ComputeTorquePush(-512, 0, 64, kOverdrive + 1);
	EXPECT_DOUBLE_EQ(0.5 / 128, slower.vx);
	const Push north = ComputeTorquePush(512, 64, 0, 0);
	EXPECT_DOUBLE_EQ(0, north.vx);
	EXPECT_DOUBLE_EQ(0.5, north.vy);
}

// [Doruk-Aksoy] A push past 2 units a tic shifts up a gear and halves until its square is 4 or less, never past kMaxGear.
TEST(CorpseSlide, AStrongPushGoesIntoOverdrive)
{
	const Push p = ComputeTorquePush(-8192, 0, 64, 0);
	EXPECT_DOUBLE_EQ(0.5, p.vx);
	EXPECT_EQ(4, p.gear);
	const Push top = ComputeTorquePush(1e10, 0, 64, kMaxGear - 1);
	EXPECT_EQ(kMaxGear, top.gear);
	EXPECT_NEAR(-1e10 / 32768.0 / 64 / 65536 * 64 / 2, top.vx, 1e-9);
}

// [Doruk-Aksoy] A line of no length pushes nothing.
TEST(CorpseSlide, ADegenerateLinePushesNothing)
{
	const Push p = ComputeTorquePush(100, 0, 0, 3);
	EXPECT_EQ(0, p.vx);
	EXPECT_EQ(0, p.vy);
	EXPECT_EQ(3, p.gear);
}

// [Doruk-Aksoy] Two still tics reset the gear; any push climbs it, up to kMaxGear.
TEST(CorpseSlide, TheGearClimbsWhileFallingAndResetsAtRest)
{
	EXPECT_EQ(0, ComputeTorqueGear(false, false, 5));
	EXPECT_EQ(6, ComputeTorqueGear(true, false, 5));
	EXPECT_EQ(kMaxGear, ComputeTorqueGear(false, true, kMaxGear - 1));
	EXPECT_EQ(kMaxGear, ComputeTorqueGear(true, true, kMaxGear));
}
