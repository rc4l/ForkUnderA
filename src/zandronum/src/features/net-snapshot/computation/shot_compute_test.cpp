// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "shot_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

static SnapShotPuff Puff(unsigned int classId, double x, int tic, bool paired = false)
{
	SnapShotPuff p = { classId, x, 0.0, 0.0, tic, true, paired };
	return p;
}

// [Kaori-Chani] Only a spawn of a kept predicted puff's class, in its window, is a server puff the
// line counts, so a new mirror of a monster or a puff long after the shot is not.
TEST(SnapshotShots, AServerPuffIsCountedOnlyWhenItsClassWasPredictedInTheWindow)
{
	const SnapShotPuff puffs[] = { Puff(5, 100.0, 10, true) };
	EXPECT_TRUE(ComputeShotPuffCandidate(puffs, 1, 5, 10 + kSnapShotWindowTics));
	EXPECT_FALSE(ComputeShotPuffCandidate(puffs, 1, 6, 12));
	EXPECT_FALSE(ComputeShotPuffCandidate(puffs, 1, 5, 9));
	EXPECT_FALSE(ComputeShotPuffCandidate(puffs, 1, 5, 10 + kSnapShotWindowTics + 1));
	EXPECT_FALSE(ComputeShotPuffCandidate(puffs, 0, 5, 12));
}

// [Kaori-Chani] A server puff of the predicted one's class, where it landed, after it, doubles it.
TEST(SnapshotShots, AServerPuffDoublesThePredictedOneItLandsOn)
{
	const SnapShotPuff puffs[] = { Puff(5, 100.0, 10) };
	EXPECT_EQ(0, ComputeShotPuffPair(puffs, 1, 5, 103.0, 0.0, 4.0, 14));
}

// [Kaori-Chani] Another class, another place, a server puff from before it or long after it is
// not the predicted puff's double.
TEST(SnapshotShots, ClassPlaceAndTimeMustAllAgree)
{
	const SnapShotPuff puffs[] = { Puff(5, 100.0, 10) };
	EXPECT_EQ(-1, ComputeShotPuffPair(puffs, 1, 6, 100.0, 0.0, 0.0, 14));
	EXPECT_EQ(-1, ComputeShotPuffPair(puffs, 1, 5, 109.0, 0.0, 0.0, 14));
	EXPECT_EQ(-1, ComputeShotPuffPair(puffs, 1, 5, 100.0, 0.0, 17.0, 14));
	EXPECT_EQ(-1, ComputeShotPuffPair(puffs, 1, 5, 100.0, 0.0, 0.0, 9));
	EXPECT_EQ(-1, ComputeShotPuffPair(puffs, 1, 5, 100.0, 0.0, 0.0, 10 + kSnapShotWindowTics + 1));
	EXPECT_EQ(0, ComputeShotPuffPair(puffs, 1, 5, 100.0, 0.0, 0.0, 10 + kSnapShotWindowTics));
}

// [Kaori-Chani] Quick shots at one spot: each server puff takes the oldest predicted one still
// unpaired, so two shots never count against one prediction.
TEST(SnapshotShots, EachPredictedPuffPairsOnceOldestFirst)
{
	const SnapShotPuff puffs[] = { Puff(5, 100.0, 12), Puff(5, 100.0, 10, true),
		Puff(5, 100.0, 11) };
	EXPECT_EQ(2, ComputeShotPuffPair(puffs, 3, 5, 100.0, 0.0, 0.0, 20));
	const SnapShotPuff allPaired[] = { Puff(5, 100.0, 10, true) };
	EXPECT_EQ(-1, ComputeShotPuffPair(allPaired, 1, 5, 100.0, 0.0, 0.0, 20));
}
