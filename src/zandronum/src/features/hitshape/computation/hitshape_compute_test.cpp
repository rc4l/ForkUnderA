// [MGOOOOOO] Tests for the polygon hit shape's maths (features/hitshape).
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
#include "gtest/gtest.h"

#include <climits>
#include <cmath>
#include <cstdint>
#include <limits>

#include "features/hitshape/computation/hitshape_compute.h"

using namespace zx::hitshape;

namespace
{
	const double kPi = 3.14159265358979323846;
	// [MGOOOOOO] One map unit in raw 16.16.
	const int64_t kUnit = 65536;
	// [MGOOOOOO] How far a 16.16 normal's rounding can move a reading, relative to the distance read.
	const double kRounding = 2e-5;
	const int kAllSides[] = { 4, 8, 12, 16, 20, 24, 28, 32 };

	int64_t Magnitude(int64_t v)
	{
		return v < 0 ? -v : v;
	}

	int64_t Larger(int64_t a, int64_t b)
	{
		return a > b ? a : b;
	}

	// [MGOOOOOO] A raw offset r map units from the centre at an angle, rounded to the nearest raw unit.
	int64_t RawX(double r, double angle)
	{
		return static_cast<int64_t>(std::llround(r * kUnit * std::cos(angle)));
	}

	int64_t RawY(double r, double angle)
	{
		return static_cast<int64_t>(std::llround(r * kUnit * std::sin(angle)));
	}
}

// ---- ComputeHitSides -------------------------------------------------------

TEST(HitShapeSides, BelowEightIsTheBox)
{
	EXPECT_EQ(4, ComputeHitSides(INT_MIN));
	EXPECT_EQ(4, ComputeHitSides(-1));
	EXPECT_EQ(4, ComputeHitSides(0));
	EXPECT_EQ(4, ComputeHitSides(3));
	EXPECT_EQ(4, ComputeHitSides(4));
	EXPECT_EQ(4, ComputeHitSides(7));
}

TEST(HitShapeSides, RoundsDownToAMultipleOfFour)
{
	EXPECT_EQ(8, ComputeHitSides(8));
	EXPECT_EQ(8, ComputeHitSides(9));
	EXPECT_EQ(8, ComputeHitSides(11));
	EXPECT_EQ(12, ComputeHitSides(12));
	EXPECT_EQ(28, ComputeHitSides(31));
	EXPECT_EQ(32, ComputeHitSides(32));
}

TEST(HitShapeSides, CapsAtThirtyTwo)
{
	EXPECT_EQ(32, ComputeHitSides(33));
	EXPECT_EQ(32, ComputeHitSides(1000));
	EXPECT_EQ(32, ComputeHitSides(INT_MAX));
}

// ---- ComputeHitNormal ------------------------------------------------------

TEST(HitShapeNormal, TheBoxFacesTheFourAxes)
{
	EXPECT_EQ(65536, ComputeHitNormal(4, 0).x);
	EXPECT_EQ(0, ComputeHitNormal(4, 0).y);
	EXPECT_EQ(0, ComputeHitNormal(4, 1).x);
	EXPECT_EQ(65536, ComputeHitNormal(4, 1).y);
	EXPECT_EQ(-65536, ComputeHitNormal(4, 2).x);
	EXPECT_EQ(0, ComputeHitNormal(4, 2).y);
	EXPECT_EQ(0, ComputeHitNormal(4, 3).x);
	EXPECT_EQ(-65536, ComputeHitNormal(4, 3).y);
}

TEST(HitShapeNormal, EveryFaceIsTheRoundedUnitVectorAtItsAngle)
{
	for (int sides : kAllSides)
	{
		for (int face = 0; face < sides; ++face)
		{
			const HitNormal n = ComputeHitNormal(sides, face);
			const double angle = 2.0 * kPi * face / sides;
			EXPECT_NEAR(std::cos(angle) * 65536.0, n.x, 0.5) << sides << " sides, face " << face;
			EXPECT_NEAR(std::sin(angle) * 65536.0, n.y, 0.5) << sides << " sides, face " << face;
		}
	}
}

TEST(HitShapeNormal, FacesWrapAround)
{
	for (int sides : kAllSides)
	{
		EXPECT_EQ(ComputeHitNormal(sides, sides - 1).x, ComputeHitNormal(sides, -1).x);
		EXPECT_EQ(ComputeHitNormal(sides, sides - 1).y, ComputeHitNormal(sides, -1).y);
		EXPECT_EQ(ComputeHitNormal(sides, 0).x, ComputeHitNormal(sides, sides).x);
		EXPECT_EQ(ComputeHitNormal(sides, 3).y, ComputeHitNormal(sides, 2 * sides + 3).y);
	}
}

TEST(HitShapeNormal, AnUnevenCountActsAsTheOneItRoundsTo)
{
	for (int face = 0; face < 8; ++face)
	{
		EXPECT_EQ(ComputeHitNormal(8, face).x, ComputeHitNormal(9, face).x);
		EXPECT_EQ(ComputeHitNormal(8, face).y, ComputeHitNormal(9, face).y);
		EXPECT_EQ(ComputeHitNormal(4, face).x, ComputeHitNormal(0, face).x);
		EXPECT_EQ(ComputeHitNormal(4, face).y, ComputeHitNormal(0, face).y);
	}
}

// ---- ComputeHitCorner ------------------------------------------------------

TEST(HitShapeCorner, TheBoxCornersAreExact)
{
	EXPECT_EQ(1.0, ComputeHitCorner(4, 0).x);
	EXPECT_EQ(1.0, ComputeHitCorner(4, 0).y);
	EXPECT_EQ(-1.0, ComputeHitCorner(4, 1).x);
	EXPECT_EQ(1.0, ComputeHitCorner(4, 1).y);
	EXPECT_EQ(-1.0, ComputeHitCorner(4, 2).x);
	EXPECT_EQ(-1.0, ComputeHitCorner(4, 2).y);
	EXPECT_EQ(1.0, ComputeHitCorner(4, 3).x);
	EXPECT_EQ(-1.0, ComputeHitCorner(4, 3).y);
}

TEST(HitShapeCorner, EveryCornerSitsOnBothItsFacesHalfwayBetweenThem)
{
	for (int sides : kAllSides)
	{
		const double reach = 1.0 / std::cos(kPi / sides);
		for (int face = 0; face < sides; ++face)
		{
			const HitCorner c = ComputeHitCorner(sides, face);
			const HitNormal a = ComputeHitNormal(sides, face);
			const HitNormal b = ComputeHitNormal(sides, face + 1);
			EXPECT_NEAR(1.0, (a.x * c.x + a.y * c.y) / 65536.0, 1e-9) << sides << " sides, face " << face;
			EXPECT_NEAR(1.0, (b.x * c.x + b.y * c.y) / 65536.0, 1e-9) << sides << " sides, face " << face;
			const double angle = (face + 0.5) * 2.0 * kPi / sides;
			EXPECT_NEAR(reach * std::cos(angle), c.x, 1e-4) << sides << " sides, face " << face;
			EXPECT_NEAR(reach * std::sin(angle), c.y, 1e-4) << sides << " sides, face " << face;
		}
	}
}

// ---- ComputeHitGauge -------------------------------------------------------

TEST(HitShapeGauge, TheBoxIsTheLargerOffset)
{
	const int64_t values[] = { 0, 1, -1, 17 * kUnit, -17 * kUnit, 64 * kUnit + 5, -(INT64_C(1) << 20) * kUnit };
	for (int64_t dx : values)
		for (int64_t dy : values)
			EXPECT_EQ(Larger(Magnitude(dx), Magnitude(dy)), ComputeHitGauge(dx, dy, 4)) << dx << ", " << dy;
}

TEST(HitShapeGauge, EveryShapeHasAFlatSideOnEachAxis)
{
	for (int sides : kAllSides)
	{
		EXPECT_EQ(64 * kUnit, ComputeHitGauge(64 * kUnit, 0, sides)) << sides;
		EXPECT_EQ(64 * kUnit, ComputeHitGauge(-64 * kUnit, 0, sides)) << sides;
		EXPECT_EQ(64 * kUnit, ComputeHitGauge(0, 64 * kUnit, sides)) << sides;
		EXPECT_EQ(64 * kUnit, ComputeHitGauge(0, -64 * kUnit, sides)) << sides;
	}
}

TEST(HitShapeGauge, TheOctagonTrimsTheBoxCorner)
{
	// [MGOOOOOO] 80 units out on the diagonal of a radius-64 shape: inside the box, whose corner reaches 90.5, but past the octagon's flat side at 64.
	const int64_t radius = 64 * kUnit;
	const int64_t d = RawX(80.0, kPi / 4);
	EXPECT_LT(ComputeHitGauge(d, d, 4), radius);
	EXPECT_GT(ComputeHitGauge(d, d, 8), radius);
	EXPECT_NEAR(80.0 * kUnit, static_cast<double>(ComputeHitGauge(d, d, 8)), 80.0 * kUnit * kRounding);
}

TEST(HitShapeGauge, TowardAFaceItReadsTheDistance)
{
	for (int sides : kAllSides)
	{
		for (int face = 0; face < sides; ++face)
		{
			const double angle = 2.0 * kPi * face / sides;
			const int64_t g = ComputeHitGauge(RawX(100.0, angle), RawY(100.0, angle), sides);
			EXPECT_NEAR(100.0 * kUnit, static_cast<double>(g), 100.0 * kUnit * kRounding) << sides << " sides, face " << face;
		}
	}
}

TEST(HitShapeGauge, TowardACornerItReadsTheDistanceAcrossToTheFlatSides)
{
	for (int sides : kAllSides)
	{
		for (int face = 0; face < sides; ++face)
		{
			const double angle = (face + 0.5) * 2.0 * kPi / sides;
			const int64_t g = ComputeHitGauge(RawX(100.0, angle), RawY(100.0, angle), sides);
			EXPECT_NEAR(100.0 * kUnit * std::cos(kPi / sides), static_cast<double>(g), 100.0 * kUnit * kRounding) << sides << " sides, face " << face;
		}
	}
}

TEST(HitShapeGauge, IsTheSameInAllEightOctants)
{
	const int64_t points[][2] = { { 37 * kUnit, 11 * kUnit }, { 5 * kUnit, 90 * kUnit }, { 123 * kUnit, 123 * kUnit }, { 7, 3 } };
	for (int sides : kAllSides)
	{
		for (const int64_t *p : points)
		{
			const int64_t g = ComputeHitGauge(p[0], p[1], sides);
			EXPECT_EQ(g, ComputeHitGauge(-p[0], p[1], sides));
			EXPECT_EQ(g, ComputeHitGauge(p[0], -p[1], sides));
			EXPECT_EQ(g, ComputeHitGauge(-p[0], -p[1], sides));
			EXPECT_EQ(g, ComputeHitGauge(p[1], p[0], sides));
			EXPECT_EQ(g, ComputeHitGauge(-p[1], -p[0], sides));
		}
	}
}

TEST(HitShapeGauge, LiesBetweenTheBoxAndTheCircle)
{
	for (int sides : kAllSides)
	{
		for (int step = 0; step < 90; ++step)
		{
			const double angle = step * kPi / 45.0;
			const int64_t dx = RawX(50.0, angle), dy = RawY(50.0, angle);
			const int64_t g = ComputeHitGauge(dx, dy, sides);
			EXPECT_GE(g, Larger(Magnitude(dx), Magnitude(dy))) << sides << " sides, step " << step;
			EXPECT_LE(static_cast<double>(g), std::hypot(static_cast<double>(dx), static_cast<double>(dy)) * (1.0 + kRounding) + 1.0) << sides << " sides, step " << step;
		}
	}
}

TEST(HitShapeGauge, FarOffsetsAreCapped)
{
	const int64_t cap = INT64_C(1) << 44;
	EXPECT_EQ(cap, ComputeHitGauge(INT64_MIN, 0, 4));
	EXPECT_EQ(cap, ComputeHitGauge(INT64_MAX, 0, 4));
	EXPECT_EQ(cap, ComputeHitGauge(0, INT64_MIN, 32));
	EXPECT_GT(ComputeHitGauge(INT64_MIN, INT64_MAX, 8), cap);
}

TEST(HitShapeGauge, AnUnevenCountActsAsTheOneItRoundsTo)
{
	const int64_t d = 50 * kUnit;
	EXPECT_EQ(ComputeHitGauge(d, d / 2, 8), ComputeHitGauge(d, d / 2, 9));
	EXPECT_EQ(ComputeHitGauge(d, d / 2, 4), ComputeHitGauge(d, d / 2, 0));
}

// ---- ComputeHitRaySpan -----------------------------------------------------

TEST(HitShapeRaySpan, TheBoxMatchesItsSlabs)
{
	const HitSpan along = ComputeHitRaySpan(-100.0, 3.0, 1.0, 0.0, 10.0, 4);
	ASSERT_TRUE(along.hit);
	EXPECT_DOUBLE_EQ(90.0, along.enter);
	EXPECT_DOUBLE_EQ(110.0, along.exit);

	const HitSpan slanted = ComputeHitRaySpan(-100.0, -100.0, 1.0, 1.0, 10.0, 4);
	ASSERT_TRUE(slanted.hit);
	EXPECT_DOUBLE_EQ(90.0, slanted.enter);
	EXPECT_DOUBLE_EQ(110.0, slanted.exit);
}

TEST(HitShapeRaySpan, EveryShapeIsEnteredAtItsFlatSideOnAnAxis)
{
	for (int sides : kAllSides)
	{
		const HitSpan s = ComputeHitRaySpan(-100.0, 0.0, 1.0, 0.0, 10.0, sides);
		ASSERT_TRUE(s.hit) << sides;
		EXPECT_DOUBLE_EQ(90.0, s.enter) << sides;
		EXPECT_DOUBLE_EQ(110.0, s.exit) << sides;
	}
}

TEST(HitShapeRaySpan, ADiagonalLinePastTheOctagonStillMeetsTheBoxCorner)
{
	// [MGOOOOOO] A 45-degree line passing 80 from the centre of a radius-64 shape meets the box's corner, which reaches 90.5, but not the octagon.
	const double far = 80.0 / std::sqrt(2.0);
	EXPECT_TRUE(ComputeHitRaySpan(far - 200.0, far + 200.0, 1.0, -1.0, 64.0, 4).hit);
	EXPECT_FALSE(ComputeHitRaySpan(far - 200.0, far + 200.0, 1.0, -1.0, 64.0, 8).hit);

	// [MGOOOOOO] At 60 from the centre both are met.
	const double near = 60.0 / std::sqrt(2.0);
	EXPECT_TRUE(ComputeHitRaySpan(near - 200.0, near + 200.0, 1.0, -1.0, 64.0, 4).hit);
	EXPECT_TRUE(ComputeHitRaySpan(near - 200.0, near + 200.0, 1.0, -1.0, 64.0, 8).hit);
}

TEST(HitShapeRaySpan, ALineAlongAFaceIsInOnlyOnItsInnerSide)
{
	EXPECT_FALSE(ComputeHitRaySpan(-100.0, 20.0, 1.0, 0.0, 10.0, 4).hit);
	EXPECT_TRUE(ComputeHitRaySpan(-100.0, 10.0, 1.0, 0.0, 10.0, 4).hit);
	const HitSpan inside = ComputeHitRaySpan(-100.0, 5.0, 1.0, 0.0, 10.0, 4);
	ASSERT_TRUE(inside.hit);
	EXPECT_DOUBLE_EQ(90.0, inside.enter);
	EXPECT_DOUBLE_EQ(110.0, inside.exit);
}

TEST(HitShapeRaySpan, ASlantedLinePassingAboveIsAMiss)
{
	EXPECT_FALSE(ComputeHitRaySpan(-100.0, 12.0, 1.0, 0.05, 10.0, 4).hit);
}

TEST(HitShapeRaySpan, AStartInsideIsEnteredBehindIt)
{
	const HitSpan s = ComputeHitRaySpan(0.0, 0.0, 1.0, 0.0, 10.0, 8);
	ASSERT_TRUE(s.hit);
	EXPECT_DOUBLE_EQ(-10.0, s.enter);
	EXPECT_DOUBLE_EQ(10.0, s.exit);
}

TEST(HitShapeRaySpan, ALineWithNoDirectionIsInOnlyWhereItStands)
{
	const HitSpan in = ComputeHitRaySpan(1.0, 2.0, 0.0, 0.0, 10.0, 8);
	ASSERT_TRUE(in.hit);
	EXPECT_TRUE(std::isinf(in.enter) && in.enter < 0.0);
	EXPECT_TRUE(std::isinf(in.exit) && in.exit > 0.0);
	EXPECT_FALSE(ComputeHitRaySpan(50.0, 0.0, 0.0, 0.0, 10.0, 8).hit);
}

TEST(HitShapeRaySpan, NoRadiusIsNoShape)
{
	EXPECT_FALSE(ComputeHitRaySpan(-100.0, 0.0, 1.0, 0.0, 0.0, 8).hit);
	EXPECT_FALSE(ComputeHitRaySpan(-100.0, 0.0, 1.0, 0.0, -5.0, 8).hit);
	EXPECT_FALSE(ComputeHitRaySpan(-100.0, 0.0, 1.0, 0.0, std::numeric_limits<double>::quiet_NaN(), 8).hit);
}

// ---- ComputeHitTraceMeet ---------------------------------------------------

TEST(HitShapeTraceMeet, ATraceFromOutsideMeetsWhereItEnters)
{
	const HitMeet m = ComputeHitTraceMeet(-100.0, 0.0, 200.0, 0.0, 10.0, 8, false);
	ASSERT_TRUE(m.hit);
	EXPECT_DOUBLE_EQ(0.45, m.frac);
}

TEST(HitShapeTraceMeet, ATraceFromInsideMeetsAtItsStart)
{
	const HitMeet m = ComputeHitTraceMeet(2.0, -3.0, 200.0, 0.0, 10.0, 8, false);
	ASSERT_TRUE(m.hit);
	EXPECT_DOUBLE_EQ(0.0, m.frac);
}

TEST(HitShapeTraceMeet, AShapeBehindTheTraceIsNotMet)
{
	EXPECT_FALSE(ComputeHitTraceMeet(100.0, 0.0, 200.0, 0.0, 10.0, 8, false).hit);
}

TEST(HitShapeTraceMeet, AMissIsAMissEitherWay)
{
	EXPECT_FALSE(ComputeHitTraceMeet(-100.0, 50.0, 200.0, 0.0, 10.0, 8, false).hit);
	EXPECT_FALSE(ComputeHitTraceMeet(-100.0, 50.0, 200.0, 0.0, 10.0, 8, true).hit);
}

TEST(HitShapeTraceMeet, TheCrossSectionCountsLevelWithTheCentre)
{
	const HitMeet m = ComputeHitTraceMeet(-100.0, 3.0, 200.0, 0.0, 10.0, 8, true);
	ASSERT_TRUE(m.hit);
	EXPECT_DOUBLE_EQ(0.5, m.frac);
}

TEST(HitShapeTraceMeet, TheCrossSectionBehindTheStartIsNotMet)
{
	EXPECT_FALSE(ComputeHitTraceMeet(5.0, 0.0, 200.0, 0.0, 10.0, 8, true).hit);
}

TEST(HitShapeTraceMeet, TheCrossSectionOfATraceWithNoLengthIsItsStart)
{
	const HitMeet m = ComputeHitTraceMeet(1.0, 1.0, 0.0, 0.0, 10.0, 8, true);
	ASSERT_TRUE(m.hit);
	EXPECT_DOUBLE_EQ(0.0, m.frac);
}
