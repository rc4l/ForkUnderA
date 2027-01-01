// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "features/interpolation/computation/retire_compute.h"

#include <cstdint>

#include <gtest/gtest.h>

using namespace zx::interpolation;

TEST(InterpolationRetire, AHeldOneStaysThroughAnyTic)
{
	EXPECT_FALSE(ComputeRetiresAtTic(1, false));
	EXPECT_FALSE(ComputeRetiresAtTic(2, true));
}

TEST(InterpolationRetire, AReleasedOneStaysForTheTicThatMovedIt)
{
	// [Doruk-Aksoy] A door's thinker ends on the tic its last step is taken, and that step must still be drawn between tics.
	EXPECT_FALSE(ComputeRetiresAtTic(0, true));
}

TEST(InterpolationRetire, AReleasedOneGoesOnceATicMovesNothing)
{
	EXPECT_TRUE(ComputeRetiresAtTic(0, false));
	EXPECT_TRUE(ComputeRetiresAtTic(-1, false));
}

TEST(InterpolationRetire, AServerRetiresOnRelease)
{
	EXPECT_TRUE(ComputeRetiresOnRelease(0, true, false));
	EXPECT_FALSE(ComputeRetiresOnRelease(0, false, false));
	EXPECT_FALSE(ComputeRetiresOnRelease(1, true, false));
}

// [Doruk-Aksoy] NT2F MAP34's fan: ceilings that jump 120 units in a tic were drawn flying between their ends.
TEST(InterpolationRetire, AnInstantMoverRetiresItsOwnButNeverOneAnotherHolds)
{
	EXPECT_TRUE(ComputeRetiresOnRelease(0, false, true));
	EXPECT_FALSE(ComputeRetiresOnRelease(1, false, true));
}

// [MGOOOOOO] A floor's plane distance is its height negated, so a rising floor's falls.
TEST(InterpolationRetire, AFloorIsInstantWhereOneTicTakesItToItsEnd)
{
	EXPECT_TRUE(ComputeFloorInstant<int64_t>(1, 384, 0, -192));
	EXPECT_TRUE(ComputeFloorInstant<int64_t>(-1, 192, -192, 0));
	EXPECT_FALSE(ComputeFloorInstant<int64_t>(1, 191, 0, -192));
	EXPECT_FALSE(ComputeFloorInstant<int64_t>(-1, 8, -192, 0));
}

TEST(InterpolationRetire, AFloorSentTheWayThatLeadsFromItsEndIsInstant)
{
	EXPECT_TRUE(ComputeFloorInstant<int64_t>(1, 8, 0, 192));
	EXPECT_TRUE(ComputeFloorInstant<int64_t>(-1, 8, 0, -192));
}

TEST(InterpolationRetire, ACeilingIsInstantByTheEndItsWayLeadsTo)
{
	EXPECT_TRUE(ComputeCeilingInstant<int64_t>(-1, 384, 256, 64, 256));
	EXPECT_FALSE(ComputeCeilingInstant<int64_t>(-1, 191, 256, 64, 256));
	EXPECT_TRUE(ComputeCeilingInstant<int64_t>(1, 192, 64, 64, 256));
	EXPECT_FALSE(ComputeCeilingInstant<int64_t>(1, 8, 64, 64, 256));
}
