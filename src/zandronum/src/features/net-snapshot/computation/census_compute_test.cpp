// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "census_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Doruk-Aksoy] An actor with no reason to be left out is captured.
TEST(SnapshotCensus, PlainActorIsPresent)
{
	EXPECT_EQ(SNAPCENSUS_PRESENT, ComputeCensusAbsence(false, false, false, false));
}

// [Doruk-Aksoy] Each reason alone leaves the actor out under its own name.
TEST(SnapshotCensus, EachReasonAloneNamesItself)
{
	EXPECT_EQ(SNAPCENSUS_SPECTATOR, ComputeCensusAbsence(true, false, false, false));
	EXPECT_EQ(SNAPCENSUS_OWNED, ComputeCensusAbsence(false, true, false, false));
	EXPECT_EQ(SNAPCENSUS_HIDDEN, ComputeCensusAbsence(false, false, true, false));
}

// [Doruk-Aksoy] With several reasons the first wins, so owned inventory keeps its count however it was hidden.
TEST(SnapshotCensus, FirstReasonWins)
{
	EXPECT_EQ(SNAPCENSUS_SPECTATOR, ComputeCensusAbsence(true, true, true, true));
	EXPECT_EQ(SNAPCENSUS_OWNED, ComputeCensusAbsence(false, true, true, true));
}

// [Kaori-Chani] A map thing each client spawns itself is left out, after every other reason.
TEST(SnapshotCensus, ClientSpawnedMapThingIsLeftOut)
{
	EXPECT_EQ(SNAPCENSUS_CLIENTSPAWNED, ComputeCensusAbsence(false, false, false, true));
	EXPECT_EQ(SNAPCENSUS_HIDDEN, ComputeCensusAbsence(false, false, true, true));
}

// [Kaori-Chani] An enter carries the shooter its id entered with, and none once the target is gone.
TEST(SnapshotCensus, AnEnterKeepsTheShooterItsIdEnteredWith)
{
	EXPECT_EQ(7u, ComputeEnterShooter(true, true, 3u, 7u)) << "entering takes what it finds";
	EXPECT_EQ(0u, ComputeEnterShooter(true, false, 3u, 0u)) << "entering with none";
	EXPECT_EQ(7u, ComputeEnterShooter(false, true, 7u, 0u)) << "the explosion cleared its bit";
	EXPECT_EQ(7u, ComputeEnterShooter(false, true, 7u, 9u)) << "a reflection changed its target";
	EXPECT_EQ(0u, ComputeEnterShooter(false, false, 7u, 0u)) << "its shooter is gone";
}

// [Kaori-Chani] A told shooter stands over the enter's, which comes back once no set tells one.
TEST(SnapshotCensus, AToldShooterStandsOverTheEntersUntilNoneIsTold)
{
	EXPECT_EQ(9u, ComputeGhostShooter(7u, true, 9u)) << "a reflection told";
	EXPECT_EQ(7u, ComputeGhostShooter(7u, false, 9u)) << "the set left it out";
	EXPECT_EQ(7u, ComputeGhostShooter(7u, false, 0u));
}
