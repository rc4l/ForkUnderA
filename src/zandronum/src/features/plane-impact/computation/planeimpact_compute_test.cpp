// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Tests for where a missile that struck a floor or ceiling mid-step first touched it.
#include "gtest/gtest.h"
#include "features/plane-impact/computation/planeimpact_compute.h"

namespace
{
using namespace zx::planeimpact;

// [MGOOOOOO] One map unit in fixed point.
const int64_t U = 65536;

// [MGOOOOOO] A floor's gap is the box's bottom over it, a ceiling's the room left over the box's top, both below 0 once past.
TEST(ComputePlaneGap, FloorAndCeiling)
{
	EXPECT_EQ(ComputePlaneGap(false, 10 * U, 8 * U, 4 * U), 6 * U);
	EXPECT_EQ(ComputePlaneGap(false, -2 * U, 8 * U, 0), -2 * U);
	EXPECT_EQ(ComputePlaneGap(true, 120 * U, 8 * U, 128 * U), 0);
	EXPECT_EQ(ComputePlaneGap(true, 124 * U, 8 * U, 128 * U), -4 * U);
}

// [MGOOOOOO] netburrow MAP09's drill, 8 across and 4 up a tic under a ceiling at 128: its top touched at z 120, so the tic that pressed it 4 past comes back whole.
TEST(ComputeContactBack, TouchedAtTheStepsStart)
{
	const ContactBack b = ComputeContactBack(8 * U, 0, ComputePlaneGap(true, 120 * U, 8 * U, 128 * U), ComputePlaneGap(true, 124 * U, 8 * U, 128 * U));
	EXPECT_TRUE(b.crossed);
	EXPECT_EQ(b.x, 8 * U);
	EXPECT_EQ(b.y, 0);
}

// [MGOOOOOO] Halfway past the plane takes half the step back, along both axes and either sign.
TEST(ComputeContactBack, ShareOfTheStepPastThePlane)
{
	const ContactBack b = ComputeContactBack(8 * U, -6 * U, 2 * U, -2 * U);
	EXPECT_TRUE(b.crossed);
	EXPECT_EQ(b.x, 4 * U);
	EXPECT_EQ(b.y, -3 * U);
}

// [MGOOOOOO] A step that ends on the plane exactly crossed onto it with nothing to take back.
TEST(ComputeContactBack, LandsExactlyOnThePlane)
{
	const ContactBack b = ComputeContactBack(8 * U, 8 * U, 4 * U, 0);
	EXPECT_TRUE(b.crossed);
	EXPECT_EQ(b.x, 0);
	EXPECT_EQ(b.y, 0);
}

// [MGOOOOOO] No crossing to undo: already past before the step, still clear after it, or touching throughout.
TEST(ComputeContactBack, NothingCrossed)
{
	for (const ContactBack b : { ComputeContactBack(8 * U, 0, -1, -4 * U), ComputeContactBack(8 * U, 0, 4 * U, 1), ComputeContactBack(8 * U, 0, 0, 0) })
	{
		EXPECT_FALSE(b.crossed);
		EXPECT_EQ(b.x, 0);
		EXPECT_EQ(b.y, 0);
	}
}

// [MGOOOOOO] A share of a fixed-point unit rounds toward zero, so the spot never goes back past where the step began.
TEST(ComputeContactBack, RoundsTowardZero)
{
	const ContactBack b = ComputeContactBack(-5, 7, 1, -1);
	EXPECT_EQ(b.x, -2);
	EXPECT_EQ(b.y, 3);
	EXPECT_EQ(ComputeContactBack(1, 0, 2, -1).x, 0);
}

// [MGOOOOOO] A step and gaps whose product passes 64 bits still come back exact.
TEST(ComputeContactBack, HugeStepsDoNotOverflow)
{
	const int64_t big = int64_t(1) << 40;
	const ContactBack b = ComputeContactBack(big, -big, big, -big);
	EXPECT_EQ(b.x, big / 2);
	EXPECT_EQ(b.y, -big / 2);
}

// [MGOOOOOO] On a floor it struck: the floor at its bottom and room over it; sunk in, above it, or squeezed under a ceiling is not.
TEST(ComputeRestsOnStruckPlane, Floor)
{
	EXPECT_TRUE(ComputeRestsOnStruckPlane(false, 0, 128 * U, 0, 8 * U));
	EXPECT_TRUE(ComputeRestsOnStruckPlane(false, 0, 8 * U, 0, 8 * U));
	EXPECT_FALSE(ComputeRestsOnStruckPlane(false, 4 * U, 128 * U, 0, 8 * U));
	EXPECT_FALSE(ComputeRestsOnStruckPlane(false, 0, 128 * U, 4 * U, 8 * U));
	EXPECT_FALSE(ComputeRestsOnStruckPlane(false, 0, 6 * U, 0, 8 * U));
}

// [MGOOOOOO] Under a ceiling it struck: the ceiling at its top and the floor no higher than its bottom.
TEST(ComputeRestsOnStruckPlane, Ceiling)
{
	EXPECT_TRUE(ComputeRestsOnStruckPlane(true, 0, 128 * U, 120 * U, 8 * U));
	EXPECT_TRUE(ComputeRestsOnStruckPlane(true, 120 * U, 128 * U, 120 * U, 8 * U));
	EXPECT_FALSE(ComputeRestsOnStruckPlane(true, 0, 132 * U, 120 * U, 8 * U));
	EXPECT_FALSE(ComputeRestsOnStruckPlane(true, 124 * U, 128 * U, 120 * U, 8 * U));
}

// [MGOOOOOO] Only a missile that neither bounces, hugs nor slides ends on the plane.
TEST(ComputeEndsOnPlane, OnlyWhenNothingCarriesItOn)
{
	EXPECT_TRUE(ComputeEndsOnPlane(false, false, false));
	EXPECT_FALSE(ComputeEndsOnPlane(true, false, false));
	EXPECT_FALSE(ComputeEndsOnPlane(false, true, false));
	EXPECT_FALSE(ComputeEndsOnPlane(false, false, true));
}

} // namespace
