// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/codeptr_compute.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace zx::mbf21;

namespace {
const double kPi = 3.14159265358979323846;
double Length(const Vel3 &v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
}

TEST(Mbf21Codeptr, NoExtraPitchKeepsTheMissilesOwnAimAndSpeed)
{
	// [Doruk-Aksoy] Aimed 45 degrees up at speed 20: our old maths climbed at sin 45 and flew 1.2 times too fast.
	const double s = 20, h = s / std::sqrt(2.0);
	const Vel3 v = ComputeMbf21PitchedVelocity(s, h, 0, h, 0, 0);
	EXPECT_NEAR(h, v.x, 1e-9);
	EXPECT_NEAR(0, v.y, 1e-9);
	EXPECT_NEAR(h, v.z, 1e-9);
	EXPECT_NEAR(s, Length(v), 1e-9);
}

TEST(Mbf21Codeptr, AnExtraPitchTurnsDownwardAndTheAngleSetsTheHeading)
{
	const Vel3 v = ComputeMbf21PitchedVelocity(10, 10, 0, 0, kPi / 2, 30);
	EXPECT_NEAR(0, v.x, 1e-9);
	EXPECT_NEAR(10 * std::cos(kPi / 6), v.y, 1e-9);
	EXPECT_NEAR(-5, v.z, 1e-9);
	EXPECT_NEAR(10, Length(v), 1e-9);
}

TEST(Mbf21Codeptr, AStillMissileTakesThePitchAlone)
{
	const Vel3 v = ComputeMbf21PitchedVelocity(8, 0, 0, 0, 0, -90);
	EXPECT_NEAR(0, v.x, 1e-9);
	EXPECT_NEAR(8, v.z, 1e-9);
}

TEST(Mbf21Codeptr, Distance2DIsExact)
{
	EXPECT_DOUBLE_EQ(5.0, ComputeDistance2D(3, 4));
	EXPECT_DOUBLE_EQ(0.0, ComputeDistance2D(0, 0));
}
