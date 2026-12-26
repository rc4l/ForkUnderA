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
