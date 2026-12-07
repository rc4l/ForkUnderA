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
