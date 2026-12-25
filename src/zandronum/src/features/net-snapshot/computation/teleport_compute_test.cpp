// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: teleport_compute_test.cpp
//
// Description: Tests for the teleport's pure helpers: which moves are sent,
// and where a ghost's positions stand against the tic told.
//
//-----------------------------------------------------------------------------

#include "teleport_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] P_Teleport's move goes out however recently the actor moved.
TEST(SnapshotTeleport, ATeleportAlwaysSends)
{
	EXPECT_TRUE(ComputeTeleportSends(false, false, 0, 100));
	EXPECT_TRUE(ComputeTeleportSends(false, true, 99, 100));
	EXPECT_TRUE(ComputeTeleportSends(false, true, 100, 100));
}

// [Kaori-Chani] A script's first move sends, and one within the series' tics of the last is motion.
TEST(SnapshotTeleport, AScriptsMoveSendsUnlessItContinuesASeries)
{
	EXPECT_TRUE(ComputeTeleportSends(true, false, 0, 100));
	EXPECT_TRUE(ComputeTeleportSends(true, false, 99, 100)) << "another actor's tic is no series";
	EXPECT_FALSE(ComputeTeleportSends(true, true, 99, 100));
	EXPECT_FALSE(ComputeTeleportSends(true, true, 100, 100));
	EXPECT_FALSE(ComputeTeleportSends(true, true, 100 - SNAP_TELEPORT_SERIES_TICS, 100));
	EXPECT_TRUE(ComputeTeleportSends(true, true, 99 - SNAP_TELEPORT_SERIES_TICS, 100));
}

// [Kaori-Chani] A teleport out of the cull is a player's alone, whom nothing else would land.
TEST(SnapshotTeleport, APlayersTeleportGoesOutFromAnyDistance)
{
	EXPECT_TRUE(ComputeTeleportGoesTo(false, 4096.0, 4096));
	EXPECT_FALSE(ComputeTeleportGoesTo(false, 4097.0, 4096));
	EXPECT_TRUE(ComputeTeleportGoesTo(true, 4097.0, 4096));
}

// [Kaori-Chani] A position on the teleport's tic or later is past it, and none is without one told.
TEST(SnapshotTeleport, APositionReachesTheTeleportOnItsTic)
{
	EXPECT_FALSE(ComputeTeleportReached(true, 50, 49));
	EXPECT_TRUE(ComputeTeleportReached(true, 50, 50));
	EXPECT_TRUE(ComputeTeleportReached(true, 50, 51));
	EXPECT_FALSE(ComputeTeleportReached(false, 50, 51));
}

// [Kaori-Chani] A pair splits only with the older before the teleport and the newer at or past it.
TEST(SnapshotTeleport, APairSplitsOnlyAcrossTheTeleport)
{
	EXPECT_TRUE(ComputeTeleportSplits(true, 50, 46, 50));
	EXPECT_TRUE(ComputeTeleportSplits(true, 50, 49, 53));
	EXPECT_FALSE(ComputeTeleportSplits(true, 50, 50, 53)) << "both past it";
	EXPECT_FALSE(ComputeTeleportSplits(true, 50, 45, 49)) << "both before it";
	EXPECT_FALSE(ComputeTeleportSplits(false, 50, 46, 50));
}
