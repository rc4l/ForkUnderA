// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-specials/computation/id24specials_compute.h"

#include <cstdint>

#include <gtest/gtest.h>

using namespace zx::id24specials;

namespace {

const int64_t kUnit = 65536;

PlaneLook Plane(int64_t x, int64_t y, uint32_t angle)
{
	PlaneLook p;
	p.xoffs = x;
	p.yoffs = y;
	p.angle = angle;
	return p;
}

void ExpectPlane(const PlaneLook &want, const PlaneLook &got)
{
	EXPECT_EQ(want.xoffs, got.xoffs);
	EXPECT_EQ(want.yoffs, got.yoffs);
	EXPECT_EQ(want.angle, got.angle);
}

}

// [Doruk-Aksoy] 2048's floor offset: x against the line, y along it, as Woof's EV_RotateOffsetFlat.
TEST(ID24SpecialsCompute, AFloorOffsetMovesByTheLinesDirection)
{
	const PlaneLook got = ComputeFlatTransform(Plane(10, 20, 0), kOffsetFloor, false, 32 * kUnit, 16 * kUnit, 0x20000000u);
	ExpectPlane(Plane(10 - 32 * kUnit, 20 + 16 * kUnit, 0), got);
}

// [Doruk-Aksoy] A floor-only special leaves the ceiling as the map made it.
TEST(ID24SpecialsCompute, AFloorTransformLeavesTheCeiling)
{
	const PlaneLook ceiling = Plane(5, 6, 7);
	ExpectPlane(ceiling, ComputeFlatTransform(ceiling, kOffsetFloor | kRotateFloor, true, kUnit, kUnit, 0x40000000u));
}

// [Doruk-Aksoy] And a ceiling-only one the floor.
TEST(ID24SpecialsCompute, ACeilingTransformLeavesTheFloor)
{
	const PlaneLook floor = Plane(5, 6, 7);
	ExpectPlane(floor, ComputeFlatTransform(floor, kOffsetCeiling | kRotateCeiling, false, kUnit, kUnit, 0x40000000u));
}

// [Doruk-Aksoy] 2049's ceiling offset.
TEST(ID24SpecialsCompute, ACeilingOffsetMovesByTheLinesDirection)
{
	ExpectPlane(Plane(-64 * kUnit, -8 * kUnit, 0), ComputeFlatTransform(Plane(0, 0, 0), kOffsetCeiling, true, 64 * kUnit, -8 * kUnit, 0));
}

// [Doruk-Aksoy] 2051's rotation turns the plane back by the line's angle, wrapping as a BAM angle.
TEST(ID24SpecialsCompute, ARotationSubtractsTheLinesAngle)
{
	ExpectPlane(Plane(1, 2, 0xC0000000u), ComputeFlatTransform(Plane(1, 2, 0), kRotateFloor, false, 9 * kUnit, 9 * kUnit, 0x40000000u));
	ExpectPlane(Plane(0, 0, 0x10000000u), ComputeFlatTransform(Plane(0, 0, 0x30000000u), kRotateCeiling, true, 0, 0, 0x20000000u));
}

// [Doruk-Aksoy] 2056 offsets and turns both planes.
TEST(ID24SpecialsCompute, AllFourPartsApplyTogether)
{
	const int all = kOffsetFloor | kOffsetCeiling | kRotateFloor | kRotateCeiling;
	EXPECT_EQ(15, all);
	for (bool ceiling : { false, true })
		ExpectPlane(Plane(-kUnit, 2 * kUnit, 0xE0000000u), ComputeFlatTransform(Plane(0, 0, 0), all, ceiling, kUnit, 2 * kUnit, 0x20000000u));
}

// [Doruk-Aksoy] No parts named, nothing moves.
TEST(ID24SpecialsCompute, NoFlagsChangeNothing)
{
	const PlaneLook p = Plane(3, 4, 5);
	ExpectPlane(p, ComputeFlatTransform(p, 0, false, kUnit, kUnit, 0x40000000u));
}

// [Doruk-Aksoy] 2082-2086 pass SCROLL_BOTHSIDES and scroll a back side when the line has one.
TEST(ID24SpecialsCompute, OnlyTheBothSidesArgumentScrollsABackSide)
{
	EXPECT_TRUE(ComputeScrollsBackSide(kScrollBothSides, true));
	EXPECT_FALSE(ComputeScrollsBackSide(kScrollBothSides, false));
	EXPECT_FALSE(ComputeScrollsBackSide(0, true));
	EXPECT_FALSE(ComputeScrollsBackSide(1, true));	// [Doruk-Aksoy] a Hexen-format map's stray byte never does
	EXPECT_FALSE(ComputeScrollsBackSide(255, true));
}
