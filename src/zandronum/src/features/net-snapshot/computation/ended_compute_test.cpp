// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include <gtest/gtest.h>

#include "ended_compute.h"

using namespace zx::netsnapshot;

TEST(SnapshotEnded, ADeathRunsOnceAnOccupantAndNotInFlight)
{
	EXPECT_FALSE(ComputeEndRuns(true, false, 0, 7)) << "still on its way from the muzzle";
	EXPECT_TRUE(ComputeEndRuns(false, false, 0, 7));
	EXPECT_FALSE(ComputeEndRuns(false, true, 7, 7)) << "run already, by this mirror or one before";
	EXPECT_TRUE(ComputeEndRuns(false, true, 6, 7)) << "the id's next occupant";
	EXPECT_TRUE(ComputeEndRuns(false, false, 7, 7)) << "none run, whatever the generation reads";
}

TEST(SnapshotEnded, AMirrorIsHiddenOnceDrawnWhereItEnded)
{
	EXPECT_FALSE(ComputeEndHides(true, 0));
	EXPECT_FALSE(ComputeEndHides(false, 30)) << "drawn short of it";
	EXPECT_TRUE(ComputeEndHides(false, 0));
}

TEST(SnapshotEnded, ARecordIsKeptOnlyForWhatWouldBeMissed)
{
	EXPECT_TRUE(ComputeEndKept(false, true, false, false)) << "a flight no client was told of";
	EXPECT_FALSE(ComputeEndKept(true, true, false, false)) << "told, and nothing to run";
	EXPECT_FALSE(ComputeEndKept(false, false, false, false)) << "no flight and no Death";
	EXPECT_TRUE(ComputeEndKept(true, false, true, true)) << "a Death over in its tic, with a mark";
	EXPECT_FALSE(ComputeEndKept(true, false, true, false)) << "with nothing a mirror runs";
	EXPECT_FALSE(ComputeEndKept(true, false, false, true)) << "a Death that captures saw";
}

TEST(SnapshotEnded, AKeptRecordGoesOnceToldOrTooOld)
{
	EXPECT_FALSE(ComputeEndDrops(0, 0));
	EXPECT_FALSE(ComputeEndDrops(9, SNAP_END_LINGER));
	EXPECT_TRUE(ComputeEndDrops(9, SNAP_END_LINGER + 1));
	EXPECT_FALSE(ComputeEndDrops(SNAP_END_HOLD - 1, 0));
	EXPECT_TRUE(ComputeEndDrops(SNAP_END_HOLD, 0)) << "a client that never acks it";
}

TEST(SnapshotEnded, AFlightsSpawnAgeStaysOneAClientDraws)
{
	EXPECT_EQ(0, ComputeEndSpawnAge(100, 100, true, 35));
	EXPECT_EQ(12, ComputeEndSpawnAge(112, 100, false, 35));
	EXPECT_EQ(35, ComputeEndSpawnAge(135, 100, false, 35));
	EXPECT_EQ(0, ComputeEndSpawnAge(136, 100, false, 35)) << "past the horizon, as any record's";
	EXPECT_EQ(35, ComputeEndSpawnAge(136, 100, true, 35));
}
