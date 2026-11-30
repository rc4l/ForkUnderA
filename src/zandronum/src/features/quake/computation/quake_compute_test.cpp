// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/quake/computation/quake_compute.h"

#include <gtest/gtest.h>
#include <cmath>

using namespace zx::quake;

namespace {
Clock Tics(int countdown, int start, int flags, int highpoint = 0, int miniCount = 0)
{
	Clock c = { countdown, start, highpoint, miniCount, flags };
	return c;
}
const double kPi = 3.14159265358979323846;
}

TEST(QuakeModIntensity, AlwaysDoubledWithoutAScale)
{
	EXPECT_DOUBLE_EQ(6.0, ComputeModIntensity(Tics(10, 35, 0), 3.0, false));
	EXPECT_DOUBLE_EQ(6.0, ComputeModIntensity(Tics(10, 35, kFullIntensity), 3.0, false));
}

TEST(QuakeModIntensity, ScaleDownAndScaleUpFollowTheTicsLeftAndGone)
{
	EXPECT_DOUBLE_EQ(4.0 * 10 / 40, ComputeModIntensity(Tics(10, 40, kScaleDown), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 30 / 40, ComputeModIntensity(Tics(10, 40, kScaleUp), 2.0, false));
}

// [Doruk-Aksoy] Both scales meet in the middle by default, peaking at half the tics, and QF_MAX takes the larger side instead.
TEST(QuakeModIntensity, BothScalesTakeTheSmallerSideOrWithMaxTheLarger)
{
	EXPECT_DOUBLE_EQ(4.0 * 10 / 40, ComputeModIntensity(Tics(10, 40, kScaleDown | kScaleUp), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 30 / 40, ComputeModIntensity(Tics(10, 40, kScaleDown | kScaleUp | kMax), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 20 / 40, ComputeModIntensity(Tics(10, 40, kScaleDown | kScaleUp | kFullIntensity), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 10 / 40, ComputeModIntensity(Tics(10, 40, kScaleDown | kScaleUp | kFullIntensity), 2.0, true));
}

// [Doruk-Aksoy] A high point between the start and the end: before it the scale runs up over its tics, after it down over what is left.
TEST(QuakeModIntensity, AHighPointDividesTheRiseFromTheFall)
{
	const int both = kScaleDown | kScaleUp;
	EXPECT_DOUBLE_EQ(4.0 * (10 - 4) / 10, ComputeModIntensity(Tics(36, 40, both, 10, 4), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 4 / 10, ComputeModIntensity(Tics(36, 40, both | kMax, 10, 4), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 15 / 30, ComputeModIntensity(Tics(15, 40, both, 10, 0), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 15 / 30, ComputeModIntensity(Tics(15, 40, both | kMax, 10, 0), 2.0, false));
	// [Doruk-Aksoy] Past the high point QF_MAX's scalar would pass the divider, which caps it.
	EXPECT_DOUBLE_EQ(4.0, ComputeModIntensity(Tics(-5, 40, both | kMax, 10, 0), 2.0, false));
}

TEST(QuakeModIntensity, ScaleUpReachesItsHighPointAndHoldsThere)
{
	EXPECT_DOUBLE_EQ(4.0 * 3 / 10, ComputeModIntensity(Tics(37, 40, kScaleUp, 10, 7), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0, ComputeModIntensity(Tics(20, 40, kScaleUp, 10, 0), 2.0, false));
	// [Doruk-Aksoy] A high point past the end divides by the whole run, and a high point's rise past the divider stops at it.
	EXPECT_DOUBLE_EQ(4.0 * 40 / 40, ComputeModIntensity(Tics(20, 40, kScaleUp, 50, 0), 2.0, false));
	EXPECT_DOUBLE_EQ(4.0 * 20 / 40, ComputeModIntensity(Tics(20, 40, kScaleUp, 50, 30), 2.0, false));
}

TEST(QuakeModIntensity, AScaleDownPastItsStartIsCapped)
{
	EXPECT_DOUBLE_EQ(4.0, ComputeModIntensity(Tics(50, 40, kScaleDown), 2.0, false));
}

TEST(QuakeModIntensity, NoTicsToScaleOverIsNoIntensity)
{
	EXPECT_DOUBLE_EQ(0.0, ComputeModIntensity(Tics(0, 0, kScaleDown), 2.0, false));
}

TEST(QuakeFalloff, WholeInsideThenDownToNoneAtTheRadius)
{
	EXPECT_DOUBLE_EQ(1.0, ComputeFalloff(100, 50, 300));
	EXPECT_DOUBLE_EQ(0.5, ComputeFalloff(100, 200, 300));
	EXPECT_DOUBLE_EQ(1.0, ComputeFalloff(100, 100, 300));   // [Doruk-Aksoy] exactly on the falloff distance, UZDoom's "shouldn't happen"
	EXPECT_DOUBLE_EQ(1.0, ComputeFalloff(100, 400, 300));   // [Doruk-Aksoy] and past the radius
}

TEST(QuakeFalloff, NoFalloffOrOneAtTheRadiusChangesNothing)
{
	EXPECT_DOUBLE_EQ(1.0, ComputeFalloff(0, 200, 300));
	EXPECT_DOUBLE_EQ(1.0, ComputeFalloff(-5, 200, 300));
	EXPECT_DOUBLE_EQ(1.0, ComputeFalloff(300, 299, 300));
	EXPECT_DOUBLE_EQ(1.0, ComputeFalloff(400, 401, 300));
}

TEST(QuakeModWave, OneWaveASecondAtTheFramesPoint)
{
	EXPECT_NEAR(0.0, ComputeModWave(35, 0.0, 1.0), 1e-12);
	EXPECT_NEAR(sin(10.25 * 2 * kPi / 35), ComputeModWave(11, 0.75, 1.0), 1e-12);
	EXPECT_NEAR(sin(2 * 10.25 * 2 * kPi / 35), ComputeModWave(11, 0.75, 2.0), 1e-12);
}

TEST(QuakeJiggers, RandomShakesTakeTheLargestAfterFalloff)
{
	Shake s[2] = {};
	s[0].clock = Tics(10, 35, 0);
	s[0].intensity[0] = 2; s[0].intensity[1] = 1; s[0].rollIntensity = 3; s[0].falloff = 0.5;
	s[1].clock = Tics(10, 35, kRelative);
	s[1].intensity[2] = 4; s[1].falloff = 1;
	Jiggers j = {};
	EXPECT_EQ(2, ComputeJiggers(s, 2, 0.0, j));
	EXPECT_DOUBLE_EQ(2.0, j.intensity[0]);
	EXPECT_DOUBLE_EQ(1.0, j.intensity[1]);
	EXPECT_DOUBLE_EQ(8.0, j.relIntensity[2]);
	// [Doruk-Aksoy] UZDoom halves the first quake's doubled roll of 6 by its falloff, and the second, rolling none, keeps the 3 at its falloff of 1.
	EXPECT_DOUBLE_EQ(3.0, j.rollIntensity);
	EXPECT_DOUBLE_EQ(0.0, j.rollWave);
}

TEST(QuakeJiggers, WaveShakesAddUpAndRollByTheirWave)
{
	Shake s[2] = {};
	for (Shake &one : s)
	{
		one.clock = Tics(11, 35, kWave);
		one.intensity[0] = 1; one.waveSpeed[0] = 1;
		one.rollIntensity = 2; one.rollWave = 1;
		one.falloff = 1;
	}
	s[1].clock.flags |= kRelative;
	Jiggers j = {};
	ComputeJiggers(s, 2, 0.75, j);
	// [Doruk-Aksoy] The doubled intensity times the doubled strength UZDoom scales a wave by: 4, and 8 for the doubled roll of 2.
	const double wave = sin(10.25 * 2 * kPi / 35);
	EXPECT_NEAR(4.0 * wave, j.offset[0], 1e-12);
	EXPECT_NEAR(4.0 * wave, j.relOffset[0], 1e-12);
	EXPECT_NEAR(8.0 * wave, j.rollWave, 1e-12);
	EXPECT_DOUBLE_EQ(0.0, j.rollIntensity);
}

TEST(QuakeJiggers, NoShakesIsNone)
{
	Jiggers j = {};
	EXPECT_EQ(0, ComputeJiggers(nullptr, 0, 0.0, j));
}

TEST(QuakeShakesViewer, GroundOnlyQuakesLeaveTheAirborne)
{
	EXPECT_TRUE(ComputeShakesViewer(0, false));
	EXPECT_TRUE(ComputeShakesViewer(kGroundOnly, true));
	EXPECT_FALSE(ComputeShakesViewer(kGroundOnly, false));
}

TEST(QuakeDamage, ItsOwnDamageOrTheDiceScaledAndAtLeastOne)
{
	EXPECT_EQ(6, ComputeQuakeDamage(0, 6, 1.0, 1.0));
	EXPECT_EQ(10, ComputeQuakeDamage(5, 6, 1.0, 2.0));
	EXPECT_EQ(2, ComputeQuakeDamage(5, 6, 0.5, 1.0));
	EXPECT_EQ(1, ComputeQuakeDamage(5, 6, 0.01, 1.0));
	EXPECT_EQ(1, ComputeQuakeDamage(-3, 0, 1.0, 1.0));
}

// [Doruk-Aksoy] Hexen's and UZDoom's push: half the intensity by default, where ours shifted an already fixed-point intensity 15 bits further.
TEST(QuakeThrust, HalfTheIntensityAlongTheAngleByDefault)
{
	double dvx = 0, dvy = 0;
	ComputeQuakeThrust(2, 2, 0.0, 0.5, 1.0, dvx, dvy);
	EXPECT_DOUBLE_EQ(1.0, dvx);
	EXPECT_NEAR(0.0, dvy, 1e-12);
	ComputeQuakeThrust(4, 2, kPi / 2, 0.5, 0.5, dvx, dvy);
	EXPECT_NEAR(0.0, dvx, 1e-12);
	EXPECT_DOUBLE_EQ(0.5, dvy);
}

TEST(QuakeWireIntensity, InTwoHundredFiftySixthsClampedToNine)
{
	EXPECT_EQ(0, ComputeWireIntensity(-1));
	EXPECT_EQ(384, ComputeWireIntensity(1.5));
	EXPECT_EQ(9 * 256, ComputeWireIntensity(12));
}
