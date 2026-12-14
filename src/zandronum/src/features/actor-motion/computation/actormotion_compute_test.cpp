// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-motion/computation/actormotion_compute.h"

#include <gtest/gtest.h>
#include <cstdint>

using namespace zx::actormotion;

namespace {

const int64_t kUnit = 65536;
const int64_t kStill[3] = { 0, 0, 0 };

MotionStep Recorded(int tic, int64_t dx, int64_t dy, int64_t dz, int stateTics)
{
	MotionStep step;
	const int64_t d[3] = { dx, dy, dz };
	ComputeRecordStep(step, tic, d, stateTics);
	return step;
}

} // namespace

TEST(ActorMotion, TheNumberNeverMoves)
{
	EXPECT_EQ(kGetActorMotion, 24015);
}

TEST(ActorMotion, AWalkIsAtMostTheSpeedOnEachAxis)
{
	EXPECT_TRUE(ComputeStepIsWalk(8 * kUnit, -8 * kUnit, 8 * kUnit));
	EXPECT_TRUE(ComputeStepIsWalk(0, 0, -8 * kUnit));
	EXPECT_FALSE(ComputeStepIsWalk(8 * kUnit + 1, 0, 8 * kUnit));
	EXPECT_FALSE(ComputeStepIsWalk(0, -512 * kUnit, 8 * kUnit));
}

TEST(ActorMotion, AFirstStepTakesItsFramesTics)
{
	const MotionStep step = Recorded(100, 8 * kUnit, 0, 0, 3);
	EXPECT_TRUE(step.valid);
	EXPECT_EQ(step.tic, 100);
	EXPECT_EQ(step.interval, 3);
	EXPECT_EQ(step.d[0], 8 * kUnit);
}

TEST(ActorMotion, AFrameWithNoTicsCountsAsOne)
{
	EXPECT_EQ(Recorded(5, kUnit, 0, 0, 0).interval, 1);
	EXPECT_EQ(Recorded(5, kUnit, 0, 0, -1).interval, 1);
}

TEST(ActorMotion, ALaterStepTakesTheGapSinceTheLast)
{
	MotionStep step = Recorded(100, 8 * kUnit, 0, 0, 3);
	const int64_t d[3] = { 0, 8 * kUnit, kUnit };
	ComputeRecordStep(step, 104, d, 3);
	EXPECT_EQ(step.interval, 4);
	EXPECT_EQ(step.tic, 104);
	EXPECT_EQ(step.d[0], 0);
	EXPECT_EQ(step.d[1], 8 * kUnit);
	EXPECT_EQ(step.d[2], kUnit);
}

TEST(ActorMotion, ALongGapStartsAfresh)
{
	MotionStep step = Recorded(100, 8 * kUnit, 0, 0, 3);
	const int64_t d[3] = { 8 * kUnit, 0, 0 };
	ComputeRecordStep(step, 100 + kMaxStepGap, d, 3);
	EXPECT_EQ(step.interval, kMaxStepGap);
	ComputeRecordStep(step, 100 + 3 * kMaxStepGap, d, 4);
	EXPECT_EQ(step.interval, 4);
}

TEST(ActorMotion, AStepOnTheSameTicAddsToTheLast)
{
	MotionStep step = Recorded(100, 8 * kUnit, 0, 0, 3);
	const int64_t d[3] = { -2 * kUnit, 3 * kUnit, 0 };
	ComputeRecordStep(step, 100, d, 9);
	EXPECT_EQ(step.interval, 3);
	EXPECT_EQ(step.d[0], 6 * kUnit);
	EXPECT_EQ(step.d[1], 3 * kUnit);
}

TEST(ActorMotion, AStepCountsOverItsIntervalAndThenNot)
{
	const MotionStep step = Recorded(100, 9 * kUnit, -9 * kUnit, 0, 3);
	int32_t out[3];
	for (int now = 100; now <= 102; ++now)
	{
		ComputeMotion(step, now, kStill, out);
		EXPECT_EQ(out[0], 3 * kUnit) << now;
		EXPECT_EQ(out[1], -3 * kUnit) << now;
		EXPECT_EQ(out[2], 0) << now;
	}
	ComputeMotion(step, 103, kStill, out);
	EXPECT_EQ(out[0], 0);
	ComputeMotion(step, 99, kStill, out);
	EXPECT_EQ(out[0], 0);
}

TEST(ActorMotion, VelocityAddsToTheStep)
{
	const MotionStep step = Recorded(10, 8 * kUnit, 0, 0, 4);
	const int64_t vel[3] = { kUnit, 2 * kUnit, -kUnit };
	int32_t out[3];
	ComputeMotion(step, 11, vel, out);
	EXPECT_EQ(out[0], 3 * kUnit);
	EXPECT_EQ(out[1], 2 * kUnit);
	EXPECT_EQ(out[2], -kUnit);
}

TEST(ActorMotion, NoStepGivesTheVelocity)
{
	const MotionStep none;
	const int64_t vel[3] = { 5, -6, 7 };
	int32_t out[3];
	ComputeMotion(none, 0, vel, out);
	EXPECT_EQ(out[0], 5);
	EXPECT_EQ(out[1], -6);
	EXPECT_EQ(out[2], 7);
}

TEST(ActorMotion, AStepWithNoIntervalCountsForNothing)
{
	MotionStep step;
	step.valid = true;
	step.d[0] = 8 * kUnit;
	int32_t out[3];
	ComputeMotion(step, 0, kStill, out);
	EXPECT_EQ(out[0], 0);
}

TEST(ActorMotion, TheShareRoundsHalfAwayFromZero)
{
	const MotionStep step = Recorded(0, 5, -5, 4, 2);
	int32_t out[3];
	ComputeMotion(step, 0, kStill, out);
	EXPECT_EQ(out[0], 3);
	EXPECT_EQ(out[1], -3);
	EXPECT_EQ(out[2], 2);
}

TEST(ActorMotion, TheResultSaturatesTo32Bits)
{
	const int64_t vel[3] = { INT64_C(1) << 40, -(INT64_C(1) << 40), 0 };
	int32_t out[3];
	ComputeMotion(MotionStep(), 0, vel, out);
	EXPECT_EQ(out[0], INT32_MAX);
	EXPECT_EQ(out[1], -INT32_MAX);
}
