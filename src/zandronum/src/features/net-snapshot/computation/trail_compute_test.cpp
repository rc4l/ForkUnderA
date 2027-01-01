// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "trail_compute.h"
#include <gtest/gtest.h>
#include <cmath>

using namespace zx::netsnapshot;

// [Kaori-Chani] Only a spawn inside a networked projectile's Effect, with the snapshot on, is left.
TEST(SnapshotTrail, LeftToClientsOnlyInANetworkedEffectWithTheGateOn)
{
	EXPECT_TRUE(ComputeTrailLeftToClients(true, true, true));
	EXPECT_FALSE(ComputeTrailLeftToClients(false, true, true));
	EXPECT_FALSE(ComputeTrailLeftToClients(true, false, true));
	EXPECT_FALSE(ComputeTrailLeftToClients(true, true, false));
}

// [Kaori-Chani] An eighth of the xy velocity, z ignored, else of the class's speed.
TEST(SnapshotTrail, StepIsAnEighthOfTheXyVelocityElseTheSpeed)
{
	EXPECT_DOUBLE_EQ(5.0, ComputeTrailStep(40.0, 0.0, 99.0));
	EXPECT_DOUBLE_EQ(5.0, ComputeTrailStep(-24.0, 32.0, 99.0));
	EXPECT_DOUBLE_EQ(3.0, ComputeTrailStep(0.0, 0.0, 24.0));
	EXPECT_DOUBLE_EQ(0.0, ComputeTrailStep(0.0, 0.0, 0.0));
}

// [Kaori-Chani] A tic's whole advance gives stock's eight, the last at its end.
TEST(SnapshotTrail, ATicsAdvanceGivesEight)
{
	const SnapTrailPoints p = ComputeTrailPoints(true, 40.0, 5.0, 0.0, 1);
	EXPECT_EQ(8u, p.count);
	EXPECT_DOUBLE_EQ(5.0, p.first);
	EXPECT_DOUBLE_EQ(0.0, p.carry);
}

// [Kaori-Chani] However the frames split it, the advances give as many spawns as the whole.
TEST(SnapshotTrail, SplitAdvancesCarryTheSpacing)
{
	const SnapTrailPoints a = ComputeTrailPoints(true, 17.0, 5.0, 0.0, 1);
	EXPECT_EQ(3u, a.count);
	EXPECT_DOUBLE_EQ(2.0, a.carry);
	const SnapTrailPoints b = ComputeTrailPoints(true, 23.0, 5.0, a.carry, 1);
	EXPECT_EQ(5u, b.count);
	EXPECT_DOUBLE_EQ(3.0, b.first);
	EXPECT_DOUBLE_EQ(0.0, b.carry);
	EXPECT_EQ(8u, a.count + b.count);
}

// [Kaori-Chani] An advance shorter than the step left spawns nothing and carries it all.
TEST(SnapshotTrail, AShortAdvanceOnlyCarries)
{
	const SnapTrailPoints p = ComputeTrailPoints(true, 2.0, 5.0, 1.0, 1);
	EXPECT_EQ(0u, p.count);
	EXPECT_DOUBLE_EQ(3.0, p.carry);
	const SnapTrailPoints still = ComputeTrailPoints(true, 0.0, 5.0, 4.0, 1);
	EXPECT_EQ(0u, still.count);
	EXPECT_DOUBLE_EQ(4.0, still.carry);
}

// [Kaori-Chani] One not flying, or with no step, spawns nothing and drops its carry.
TEST(SnapshotTrail, NotFlyingSpawnsNothing)
{
	const SnapTrailPoints landed = ComputeTrailPoints(false, 40.0, 5.0, 3.0, 1);
	EXPECT_EQ(0u, landed.count);
	EXPECT_DOUBLE_EQ(0.0, landed.carry);
	const SnapTrailPoints still = ComputeTrailPoints(true, 40.0, 0.0, 3.0, 1);
	EXPECT_EQ(0u, still.count);
	EXPECT_DOUBLE_EQ(0.0, still.carry);
}

// [Kaori-Chani] Past the elapsed tics' travel and one tic more is a jump; within it, flight.
TEST(SnapshotTrail, AJumpPastTheTravelSpawnsNothing)
{
	const SnapTrailPoints jump = ComputeTrailPoints(true, 100.0, 5.0, 3.0, 1);
	EXPECT_EQ(0u, jump.count);
	EXPECT_DOUBLE_EQ(0.0, jump.carry);
	EXPECT_EQ(20u, ComputeTrailPoints(true, 100.0, 5.0, 0.0, 2).count);
	EXPECT_EQ(16u, ComputeTrailPoints(true, 80.0, 5.0, 0.0, 0).count);
	EXPECT_EQ(0u, ComputeTrailPoints(true, 400.0, 5.0, 0.0, 30).count);
}

// [MGOOOOOO] Straight on, sixteen tics' travel and one tic more is flight whatever tics went by, as a far mirror's, moved one frame in eight.
TEST(SnapshotTrail, StraightOnTheTravelOfSixteenTicsIsFlight)
{
	EXPECT_EQ(64u, ComputeTrailPoints(true, 320.0, 5.0, 0.0, 1, SNAP_TRAIL_TICS, true).count);
	EXPECT_EQ(136u, ComputeTrailPoints(true, 680.0, 5.0, 0.0, 1, SNAP_TRAIL_TICS, true).count);
	EXPECT_EQ(0u, ComputeTrailPoints(true, 681.0, 5.0, 0.0, 1, SNAP_TRAIL_TICS, true).count);
	EXPECT_EQ(0u, ComputeTrailPoints(true, 320.0, 5.0, 0.0, 1, false).count);
}

// [MGOOOOOO] Forward within a sixteenth to either side; not back, across, still, or with no velocity.
TEST(SnapshotTrail, StraightOnIsAlongTheVelocity)
{
	EXPECT_TRUE(ComputeTrailStraightOn(320.0, 0.0, 40.0, 0.0));
	EXPECT_TRUE(ComputeTrailStraightOn(-240.0, 320.0, -24.0, 32.0));
	EXPECT_TRUE(ComputeTrailStraightOn(160.0, 10.0, 40.0, 0.0));
	EXPECT_TRUE(ComputeTrailStraightOn(160.0, -10.0, 40.0, 0.0));
	EXPECT_FALSE(ComputeTrailStraightOn(160.0, 11.0, 40.0, 0.0));
	EXPECT_FALSE(ComputeTrailStraightOn(-320.0, 0.0, 40.0, 0.0));
	EXPECT_FALSE(ComputeTrailStraightOn(0.0, 320.0, 40.0, 0.0));
	EXPECT_FALSE(ComputeTrailStraightOn(0.0, 0.0, 40.0, 0.0));
	EXPECT_FALSE(ComputeTrailStraightOn(320.0, 0.0, 0.0, 0.0));
}

// [Kaori-Chani] A carry out of range, from a step that shrank, starts the spacing over.
TEST(SnapshotTrail, ACarryOutOfRangeStartsOver)
{
	const SnapTrailPoints p = ComputeTrailPoints(true, 10.0, 5.0, 7.0, 1);
	EXPECT_EQ(2u, p.count);
	EXPECT_DOUBLE_EQ(5.0, p.first);
	EXPECT_DOUBLE_EQ(0.0, ComputeTrailPoints(true, 10.0, 5.0, -1.0, 1).carry);
}

// [Kaori-Chani] A spawn a hair short of the advance's end lands on it, and no carry goes negative.
TEST(SnapshotTrail, ASpawnAHairShortOfTheEndLandsOnIt)
{
	const SnapTrailPoints p = ComputeTrailPoints(true, 10.0 - 1e-12, 5.0, 0.0, 1);
	EXPECT_EQ(2u, p.count);
	EXPECT_DOUBLE_EQ(0.0, p.carry);
}

// [Kaori-Chani] A server makes no smoke, and every other machine does.
TEST(SnapshotTrail, OnlyAServerMakesNoSmoke)
{
	EXPECT_FALSE(ComputeMakesSmokeTrails(true));
	EXPECT_TRUE(ComputeMakesSmokeTrails(false));
}

// [Kaori-Chani] A rocket smokes every 4 tics and a grenade every 8, the rocket's winning.
TEST(SnapshotTrail, SmokePeriodIsStocks)
{
	EXPECT_EQ(4, ComputeSmokePeriod(true, false));
	EXPECT_EQ(8, ComputeSmokePeriod(false, true));
	EXPECT_EQ(4, ComputeSmokePeriod(true, true));
	EXPECT_EQ(0, ComputeSmokePeriod(false, false));
}

// [Kaori-Chani] Stock's Tick smokes unless the actor is NOINTERACTION, an unmorphed body, or frozen
// without NOTIMEFREEZE, standing or flying alike.
TEST(SnapshotTrail, SmokesByStocksRules)
{
	EXPECT_TRUE(ComputeSmokes(4, false, false, false, false));
	EXPECT_FALSE(ComputeSmokes(0, false, false, false, false));
	EXPECT_FALSE(ComputeSmokes(4, true, false, false, false));
	EXPECT_FALSE(ComputeSmokes(8, false, false, false, true));
	EXPECT_FALSE(ComputeSmokes(4, false, true, false, false));
	EXPECT_TRUE(ComputeSmokes(4, false, true, true, false));
	EXPECT_TRUE(ComputeSmokes(4, false, false, true, false));
	EXPECT_FALSE(ComputeSmokes(4, true, true, true, false));
}

// [Kaori-Chani] The tic that brings a mirror to its stop still smokes, as the server's did on it,
// and those after it, drawn in the same frame or not, don't.
TEST(SnapshotTrail, OneWaitingAtItsStopFliesNoTic)
{
	EXPECT_EQ(0, ComputeTicsFlown(true, false, 0.0, 2.5, 1));
	EXPECT_EQ(0, ComputeTicsFlown(true, false, 2.5, 2.5, 3)) << "a correction dying out";
	EXPECT_EQ(1, ComputeTicsFlown(true, false, 2.6, 2.5, 3));
	EXPECT_EQ(1, ComputeTicsFlown(true, false, 22.5, 2.5, 3));
	EXPECT_EQ(2, ComputeTicsFlown(true, false, 22.6, 2.5, 3));
	EXPECT_EQ(3, ComputeTicsFlown(true, false, 500.0, 2.5, 3));
	EXPECT_EQ(3, ComputeTicsFlown(true, false, 0.0, 0.0, 3));
	EXPECT_EQ(3, ComputeTicsFlown(false, true, 0.0, 2.5, 3)) << "one that stands of itself smokes";
	EXPECT_EQ(0, ComputeTicsFlown(true, true, 19.0, 2.5, 3)) << "a stop that a new record slid";
	EXPECT_EQ(1, ComputeTicsFlown(true, true, 20.0, 2.5, 3)) << "one that flew on to the next";
}

// [Kaori-Chani] A correction is an advance past its tics' travel and a tic more; a standing actor's
// none is never one, whatever its speed.
TEST(SnapshotTrail, CorrectionIsPastATicMoreOfTravel)
{
	EXPECT_FALSE(ComputeTrailCorrection(40.0, 2.5, 1));
	EXPECT_TRUE(ComputeTrailCorrection(40.5, 2.5, 1));
	EXPECT_FALSE(ComputeTrailCorrection(60.0, 2.5, 2));
	EXPECT_TRUE(ComputeTrailCorrection(181.0, 2.5, 20));
	EXPECT_FALSE(ComputeTrailCorrection(0.0, 0.0, 1));
	EXPECT_TRUE(ComputeTrailCorrection(1.0, 0.0, 1));
	EXPECT_FALSE(ComputeTrailCorrection(40.0, 2.5, 0));
}

// [Kaori-Chani] One tic at a time, the fourth spawns and the count starts over, as stock's does.
TEST(SnapshotTrail, SmokeSpawnsOnItsPeriodsTic)
{
	int counter = 0;
	unsigned int spawned = 0;
	for (int tic = 0; tic < 12; ++tic)
	{
		const SnapSmokeTics s = ComputeSmokeTics(counter, 4, 1);
		counter = s.counter;
		spawned += (s.due != 0) ? 1u : 0u;
		EXPECT_EQ(((tic % 4) == 3) ? 1u : 0u, s.due);
	}
	EXPECT_EQ(3u, spawned);
}

// [Kaori-Chani] An advance over several tics marks each tic that spawns, at most eight of them.
TEST(SnapshotTrail, SmokeOverSeveralTicsMarksEach)
{
	const SnapSmokeTics s = ComputeSmokeTics(2, 4, 7);
	EXPECT_EQ(1, s.counter);
	EXPECT_EQ(7, s.tics);
	EXPECT_EQ((1u << 1) | (1u << 5), s.due);
	EXPECT_EQ(0xFFu, ComputeSmokeTics(0, 1, 20).due);
	EXPECT_EQ(8, ComputeSmokeTics(0, 1, 20).tics);
	EXPECT_EQ(20, ComputeSmokeTics(0, 1, 20, SNAP_FLIGHT_TICS).tics) << "one that slides";
	EXPECT_EQ(0xFFFFFFFFu, ComputeSmokeTics(0, 1, 40, SNAP_FLIGHT_TICS).due);
	EXPECT_EQ(1, ComputeSmokeTics(0, 4, 0).tics);
	const SnapSmokeTics none = ComputeSmokeTics(3, 0, 4);
	EXPECT_EQ(3, none.counter);
	EXPECT_EQ(0u, none.due);
	EXPECT_EQ(1u, ComputeSmokeTics(9, 4, 4).due >> 3);
}

// [Kaori-Chani] The jitter stays in stock's 0-255, the same on every client for the same inputs,
// and varies by them.
TEST(SnapshotTrail, SmokeJitterIsAByteThatVaries)
{
	unsigned int seen[256] = {};
	for (int tic = 0; tic < 4096; ++tic)
	{
		const unsigned int j = ComputeSmokeJitter(77, tic, 0);
		ASSERT_LT(j, 256u);
		++seen[j];
	}
	unsigned int distinct = 0;
	for (unsigned int k = 0; k < 256; ++k)
		distinct += (seen[k] != 0) ? 1u : 0u;
	EXPECT_GT(distinct, 240u);
	EXPECT_EQ(ComputeSmokeJitter(5, 9, 1), ComputeSmokeJitter(5, 9, 1));
	EXPECT_NE(ComputeSmokeJitter(5, 9, 1), ComputeSmokeJitter(5, 9, 2));
}

// [Kaori-Chani] A rocket's smoke sits one tic's velocity behind the tic's start.
TEST(SnapshotTrail, RocketSmokeIsATicBehind)
{
	const double start[3] = { 1000.0, 2000.0, 3000.0 };
	const double vel[3] = { 100.0, -50.0, 25.0 };
	double at[3];
	ComputeRocketSmokeAt(start, vel, at);
	EXPECT_DOUBLE_EQ(900.0, at[0]);
	EXPECT_DOUBLE_EQ(2050.0, at[1]);
	EXPECT_DOUBLE_EQ(2975.0, at[2]);
}

// [Kaori-Chani] A grenade's smoke sits two radii back along its heading, jittered in 1024ths,
// and up two thirds of its height less an eighth of it per whole unit of fall.
TEST(SnapshotTrail, GrenadeSmokeIsTwoRadiiBackAndUp)
{
	const double F = 65536.0;
	const double start[3] = { 100.0 * F, 50.0 * F, 10.0 * F };
	const double east[3] = { 8.0 * F, 0.0, -2.0 * F };
	double at[3];
	ComputeGrenadeSmokeAt(start, east, 5.0 * F, 8.0 * F, 0, 0, at);
	EXPECT_NEAR(90.0 * F, at[0], 1e-6);
	EXPECT_NEAR(50.0 * F, at[1], 1e-6);
	EXPECT_DOUBLE_EQ(10.0 * F + (F * 2.0) + std::trunc(16.0 * F / 3.0), at[2]);
	const double north[3] = { 0.0, 8.0 * F, 0.0 };
	ComputeGrenadeSmokeAt(start, north, 5.0 * F, 8.0 * F, 3, 255, at);
	EXPECT_NEAR(100.0 * F + 3072.0, at[0], 1e-6);
	EXPECT_NEAR(40.0 * F + 261120.0, at[1], 1e-6);
}

// [Kaori-Chani] An advance as long as twelve tics' travel is a correction of a mirror on its path,
// and a slide's from its muzzle where that many are allowed.
TEST(SnapshotTrail, ASlidesAdvanceIsNoCorrection)
{
	EXPECT_TRUE(ComputeTrailCorrection(1200.0, 100.0 / 8.0, 12));
	EXPECT_FALSE(ComputeTrailCorrection(1200.0, 100.0 / 8.0, 12, SNAP_FLIGHT_TICS));
	EXPECT_EQ(0u, ComputeTrailPoints(true, 1200.0, 100.0 / 8.0, 0.0, 12).count);
	EXPECT_EQ(96u, ComputeTrailPoints(true, 1200.0, 100.0 / 8.0, 0.0, 12, SNAP_FLIGHT_TICS).count);
}
