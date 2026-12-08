// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "trail_compute.h"
#include <gtest/gtest.h>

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
