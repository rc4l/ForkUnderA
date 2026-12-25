// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "features/interpolation/computation/retire_compute.h"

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
