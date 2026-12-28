// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portaleye_compute.h"
#include "features/portals/computation/portals_compute.h"

#include <cmath>
#include <gtest/gtest.h>

using namespace zx::portaltable;

namespace {

// [Doruk-Aksoy] A portal on x = 0 going up, whose front faces east, and the eye 64 east of it looking west into it.
const PortalLineEnds kWestWall = { 0, 0, 0, 128 };
const PortalPose kEye = { 64, 32, 41, 0x80000000u };

PortalPose Through(const PortalLineEnds &origin, const PortalLineEnds &destination, const PortalPose &eye)
{
	return ComputePortalEye(ComputePortalMove(origin, destination, false, 0), eye);
}

}

// [Doruk-Aksoy] Facing lines, the usual pair, turn by nothing: the eye lands behind the destination as far as it stood in front of the origin.
TEST(PortalEye, OpposedLinesOnlyTranslate)
{
	const PortalLineEnds dst = { 512, 128, 512, 0 };
	const PortalMove m = ComputePortalMove(kWestWall, dst, false, 0);
	EXPECT_EQ(m.cosRot, 1.0);
	EXPECT_EQ(m.sinRot, 0.0);
	EXPECT_EQ(m.angleDiff, 0u);
	const PortalPose out = ComputePortalEye(m, kEye);
	EXPECT_EQ(out.x, 576.0);
	EXPECT_EQ(out.y, 32.0);
	EXPECT_EQ(out.z, 41.0);
	EXPECT_EQ(out.angle, 0x80000000u);
}

// [Doruk-Aksoy] A destination going the same way as the origin turns the eye half round about its second vertex.
TEST(PortalEye, ParallelLinesTurnHalf)
{
	const PortalLineEnds dst = { 512, 0, 512, 128 };
	const PortalMove m = ComputePortalMove(kWestWall, dst, false, 0);
	EXPECT_EQ(m.cosRot, -1.0);
	EXPECT_EQ(m.sinRot, 0.0);
	EXPECT_EQ(m.angleDiff, 0x80000000u);
	const PortalPose out = ComputePortalEye(m, kEye);
	EXPECT_EQ(out.x, 448.0);
	EXPECT_EQ(out.y, 96.0);
	EXPECT_EQ(out.angle, 0u);
}

// [Doruk-Aksoy] Square lines turn a quarter each way, exactly.
TEST(PortalEye, SquareLinesTurnQuarters)
{
	const PortalLineEnds east = { 0, 512, 128, 512 };
	PortalMove m = ComputePortalMove(kWestWall, east, false, 0);
	EXPECT_EQ(m.cosRot, 0.0);
	EXPECT_EQ(m.sinRot, 1.0);
	EXPECT_EQ(m.angleDiff, 0x40000000u);
	PortalPose out = ComputePortalEye(m, kEye);
	EXPECT_EQ(out.x, 128.0 - 32.0);
	EXPECT_EQ(out.y, 512.0 + 64.0);
	EXPECT_EQ(out.angle, 0xC0000000u);

	const PortalLineEnds west = { 128, 512, 0, 512 };
	m = ComputePortalMove(kWestWall, west, false, 0);
	EXPECT_EQ(m.cosRot, 0.0);
	EXPECT_EQ(m.sinRot, -1.0);
	EXPECT_EQ(m.angleDiff, 0xC0000000u);
	out = ComputePortalEye(m, kEye);
	EXPECT_EQ(out.x, 32.0);
	EXPECT_EQ(out.y, 512.0 - 64.0);
	EXPECT_EQ(out.angle, 0x40000000u);
}

// [Doruk-Aksoy] An odd angle turns as UZDoom's sindeg and cosdeg of the angle between the lines do.
TEST(PortalEye, OddAngleMatchesTrig)
{
	const PortalLineEnds dst = { 300, 100, 300 + 3 * 40, 100 + 4 * 40 };
	const PortalMove m = ComputePortalMove(kWestWall, dst, false, 0);
	const double pi = 3.14159265358979323846;
	const double angle = std::atan2(4.0, 3.0) - pi / 2 + pi;
	EXPECT_NEAR(m.cosRot, std::cos(angle), 1e-15);
	EXPECT_NEAR(m.sinRot, std::sin(angle), 1e-15);
	EXPECT_NEAR(double(m.angleDiff), angle / (2 * pi) * 4294967296.0, 1.0);
	const PortalPose out = ComputePortalEye(m, kEye);
	EXPECT_NEAR(out.x, 64 * std::cos(angle) - 32 * std::sin(angle) + 420, 1e-12);
	EXPECT_NEAR(out.y, 32 * std::cos(angle) + 64 * std::sin(angle) + 260, 1e-12);
}

// [Doruk-Aksoy] Through a pair and back again puts the eye exactly where it began, for opposed and square pairs.
TEST(PortalEye, RoundTripHasNoDrift)
{
	const PortalLineEnds there = { 512, 128, 512, 0 };
	PortalPose eye = kEye;
	for (int i = 0; i < 1000; i++) eye = Through(there, kWestWall, Through(kWestWall, there, eye));
	EXPECT_EQ(eye.x, kEye.x);
	EXPECT_EQ(eye.y, kEye.y);
	EXPECT_EQ(eye.angle, kEye.angle);

	const PortalLineEnds north = { 0, 512, 128, 512 };
	const PortalLineEnds northBack = { 128, 512, 0, 512 };
	eye = kEye;
	for (int i = 0; i < 1000; i++) eye = Through(northBack, kWestWall, Through(kWestWall, north, eye));
	EXPECT_EQ(eye.angle, kEye.angle);
}

// [Doruk-Aksoy] A linked portal and a line of no length only translate.
TEST(PortalEye, LinkedAndDegenerateDoNotTurn)
{
	const PortalLineEnds dst = { 512, 0, 512, 128 };
	PortalMove m = ComputePortalMove(kWestWall, dst, true, 0);
	EXPECT_EQ(m.cosRot, 1.0);
	EXPECT_EQ(m.sinRot, 0.0);
	EXPECT_EQ(m.angleDiff, 0u);
	const PortalLineEnds point = { 512, 0, 512, 0 };
	m = ComputePortalMove(kWestWall, point, false, 0);
	EXPECT_EQ(m.cosRot, 1.0);
	EXPECT_EQ(m.toX, 512.0);
	EXPECT_EQ(m.fromY, 0.0);
}

// [Doruk-Aksoy] The rise follows the alignment: none, the floors' difference or the ceilings'.
TEST(PortalEye, ZShiftByAlignment)
{
	EXPECT_EQ(ComputePortalZShift(kPorgAbsolute, 0, 128, 64, 256), 0.0);
	EXPECT_EQ(ComputePortalZShift(kPorgFloor, 0, 128, 64, 256), 64.0);
	EXPECT_EQ(ComputePortalZShift(kPorgCeiling, 0, 128, 64, 256), 128.0);
	const PortalMove m = ComputePortalMove(kWestWall, { 512, 128, 512, 0 }, false, -24);
	EXPECT_EQ(ComputePortalEye(m, kEye).z, 17.0);
}

// [Doruk-Aksoy] The front of a line is its right, and a point on the line is not in front.
TEST(PortalEye, FrontSide)
{
	EXPECT_TRUE(ComputeInFrontOfLine(kWestWall, 1, 64));
	EXPECT_FALSE(ComputeInFrontOfLine(kWestWall, -1, 64));
	EXPECT_FALSE(ComputeInFrontOfLine(kWestWall, 0, 300));
}

// [Doruk-Aksoy] A destination along y = 0 facing south, so the far side is y < 0 and the moved eye stands north of it.
static const PortalLineEnds kFarLine = { 0, 0, 128, 0 };

// [Doruk-Aksoy] On the destination or behind it is hidden, with an end on it siding with the other, so a wall meeting the destination from the eye's side never blocks the view.
TEST(PortalEye, HidesWhatLiesOnOrBehindTheDestination)
{
	EXPECT_TRUE(ComputePortalHidesLine({ 0, 0, 128, 0 }, kFarLine, 64, 100));
	EXPECT_TRUE(ComputePortalHidesLine({ 128, 0, 256, 0 }, kFarLine, 64, 100));
	EXPECT_TRUE(ComputePortalHidesLine({ 0, 20, 128, 40 }, kFarLine, 64, 100));
	EXPECT_TRUE(ComputePortalHidesLine({ 0, 0, 64, 40 }, kFarLine, 64, 100));
	EXPECT_TRUE(ComputePortalHidesLine({ 64, 40, 128, 0 }, kFarLine, 64, 100));
	EXPECT_FALSE(ComputePortalHidesLine({ 0, -20, 128, -40 }, kFarLine, 64, 100));
	EXPECT_FALSE(ComputePortalHidesLine({ 0, 0, 0, -128 }, kFarLine, 64, 100));
	EXPECT_FALSE(ComputePortalHidesLine({ 128, -128, 128, 0 }, kFarLine, 64, 100));
}

// [Doruk-Aksoy] A line across the destination's straight is hidden only when the whole destination lies on its other side from the eye.
TEST(PortalEye, HidesACrossingLineByWhereTheEyeStands)
{
	const PortalLineEnds beside = { 200, 50, 200, -50 };
	EXPECT_FALSE(ComputePortalHidesLine(beside, kFarLine, 64, 100));
	EXPECT_TRUE(ComputePortalHidesLine(beside, kFarLine, 300, 100));
	EXPECT_FALSE(ComputePortalHidesLine({ 64, 50, 64, -50 }, kFarLine, 300, 100));
	const PortalLineEnds atItsEnd = { 128, 50, 128, -50 }, atItsStart = { 0, 50, 0, -50 };
	EXPECT_TRUE(ComputePortalHidesLine(atItsEnd, kFarLine, 300, 100));
	EXPECT_FALSE(ComputePortalHidesLine(atItsEnd, kFarLine, 64, 100));
	EXPECT_TRUE(ComputePortalHidesLine(atItsStart, kFarLine, -100, 100));
}

// [Doruk-Aksoy] Only a portal with a destination and the visible flag shows its far side.
TEST(PortalEye, Shows)
{
	EXPECT_TRUE(ComputeLinePortalShows(kPortfVisible, true));
	EXPECT_TRUE(ComputeLinePortalShows(kPortfTypeInteractive, true));
	EXPECT_FALSE(ComputeLinePortalShows(kPortfVisible, false));
	EXPECT_FALSE(ComputeLinePortalShows(kPortfPassable, true));
}
