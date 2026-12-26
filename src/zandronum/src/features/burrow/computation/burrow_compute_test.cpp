// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Tests for a burrowing missile's path, the tunnel it decides, and where it is on each tic.
#include "gtest/gtest.h"
#include "features/burrow/computation/burrow_compute.h"

#include <cmath>

namespace
{
using namespace zx::burrow;

const double kTol = 1e-6;
const double kPi = 3.14159265358979323846;

Plane Flat(double h)
{
	Plane p;
	p.c = h;
	return p;
}

// [MGOOOOOO] A sector stretch with flat planes, entered through a line facing along x.
Cell Room(double u0, double floor, double ceil)
{
	Cell c;
	c.u0 = u0;
	c.floor = Flat(floor);
	c.ceiling = Flat(ceil);
	c.nx = 1;
	return c;
}

Cell Void(double u0)
{
	Cell c;
	c.u0 = u0;
	c.isVoid = true;
	c.nx = 1;
	return c;
}

// [MGOOOOOO] A missile of radius 8 and height 16 at (x, 0, z), moving at (vx, 0, vz) a tic.
Flight Missile(double x, double z, double vx, double vz, double gravity = 0)
{
	Flight f;
	f.x = x;
	f.z = z;
	f.vx = vx;
	f.vz = vz;
	f.gravity = gravity;
	f.radius = 8;
	f.height = 16;
	return f;
}

Request Asks(int surfaces, double maxDistance = 0)
{
	Request r;
	r.surfaces = surfaces;
	r.maxDistance = maxDistance;
	return r;
}

// [MGOOOOOO] A 64-thick one-sided wall whose near face is 4 units past the missile's front: void from x 12 to 76 at 10 a tic.
std::vector<Cell> Wall64()
{
	return { Room(0, 0, 128), Void(1.2), Room(7.6, 0, 128) };
}

// [MGOOOOOO] secplane_t's raw fields: a flat floor at 64 and a flat ceiling at 128 come back at those heights.
TEST(ComputePlaneFromFixed, FlatFloorAndCeiling)
{
	const double U = 65536;
	const Plane floor = ComputePlaneFromFixed(0, 0, U, -64 * U);
	EXPECT_NEAR(ComputePlaneZ(floor, 123, -45), 64, kTol);
	const Plane ceil = ComputePlaneFromFixed(0, 0, -U, 128 * U);
	EXPECT_NEAR(ComputePlaneZ(ceil, 0, 0), 128, kTol);
}

// [MGOOOOOO] A floor sloping 1 in 2 along x: normal (-1, 0, 2)/sqrt5 stored as 16.16, ic = 1/c.
TEST(ComputePlaneFromFixed, SlopedFloorMatchesZatPoint)
{
	const double U = 65536, n = std::sqrt(5.0);
	const double a = -1 / n * U, c = 2 / n * U, ic = n / 2 * U;
	const Plane p = ComputePlaneFromFixed(a, 0, ic, -10 * c);
	EXPECT_NEAR(ComputePlaneZ(p, 0, 0), 10, 1e-4);
	EXPECT_NEAR(ComputePlaneZ(p, 20, 7), 20, 1e-4);
}

// [MGOOOOOO] The path stepped as P_ZMovement steps it: move by velz, then gravity, tic after tic.
TEST(ComputeFlightPos, MatchesDiscreteSteps)
{
	const Flight f = Missile(5, 100, 3, 7, 1.25);
	double z = f.z, vz = f.vz;
	for (int n = 0; n <= 12; n++)
	{
		double x, y, pz, vx, vy, pvz;
		ComputeFlightPos(f, n, x, y, pz);
		ComputeFlightVel(f, n, vx, vy, pvz);
		EXPECT_NEAR(x, 5 + 3 * n, kTol);
		EXPECT_NEAR(y, 0, kTol);
		EXPECT_NEAR(pz, z, kTol);
		EXPECT_NEAR(vx, 3, kTol);
		EXPECT_NEAR(vy, 0, kTol);
		EXPECT_NEAR(pvz, vz, kTol);
		z += vz;
		vz -= 1.25;
	}
}

// [MGOOOOOO] The slope is the chord of each tic's step at its midpoint, half a tic's gravity ahead of the velocity.
TEST(ComputePathSlope, HalfATicAhead)
{
	const Flight f = Missile(0, 0, 3, 7, 2);
	double dx, dy, dz;
	ComputePathSlope(f, 4, dx, dy, dz);
	EXPECT_NEAR(dx, 3, kTol);
	EXPECT_NEAR(dy, 0, kTol);
	EXPECT_NEAR(dz, 7 + 1 - 8, kTol);
}

// [MGOOOOOO] A straight path's length is its speed times the tics, signed.
TEST(ComputeArcLength, StraightIsSpeedTimesTics)
{
	const Flight f = Missile(0, 0, 3, 4);
	EXPECT_NEAR(ComputeArcLength(f, 1, 3), 10, kTol);
	EXPECT_NEAR(ComputeArcLength(f, 3, 1), -10, kTol);
}

double Simpson(const Flight &f, double u1, double u2)
{
	const int n = 20000;
	const double h = (u2 - u1) / n;
	double sum = 0;
	for (int i = 0; i <= n; i++)
	{
		double dx, dy, dz;
		ComputePathSlope(f, u1 + i * h, dx, dy, dz);
		const double s = std::sqrt(dx * dx + dy * dy + dz * dz);
		sum += s * ((i == 0 || i == n) ? 1 : (i % 2) ? 4 : 2);
	}
	return sum * h / 3;
}

// [MGOOOOOO] An arc's closed form agrees with integrating its speed, over its apex and for gravity pulling up.
TEST(ComputeArcLength, ArcMatchesIntegral)
{
	Flight f = Missile(0, 0, 3, 10, 1);
	f.vy = 4;
	EXPECT_NEAR(ComputeArcLength(f, 0, 17), Simpson(f, 0, 17), 1e-6);
	f.gravity = -0.5;
	EXPECT_NEAR(ComputeArcLength(f, 2, 9), Simpson(f, 2, 9), 1e-6);
}

// [MGOOOOOO] Straight up and back down: the length counts the climb and the fall.
TEST(ComputeArcLength, VerticalArcCountsBothWays)
{
	const Flight f = Missile(0, 0, 0, 10, 1);
	EXPECT_NEAR(ComputeArcLength(f, 0, 21), Simpson(f, 0, 21), 1e-6);
}

// [MGOOOOOO] The parameter at a length undoes the length, on a line and on an arc.
TEST(ComputeParamAtLength, InvertsArcLength)
{
	const Flight line = Missile(0, 0, 3, 4);
	EXPECT_NEAR(ComputeParamAtLength(line, 2, 25), 7, kTol);
	const Flight arc = Missile(0, 0, 5, 12, 0.75);
	const double len = ComputeArcLength(arc, 2, 40);
	EXPECT_NEAR(ComputeParamAtLength(arc, 2, len), 40, 1e-6);
}

// [MGOOOOOO] No length stays put, and a missile at rest with no gravity never gets anywhere.
TEST(ComputeParamAtLength, NothingToRun)
{
	const Flight f = Missile(0, 0, 3, 4);
	EXPECT_EQ(ComputeParamAtLength(f, 5, 0), 5);
	EXPECT_EQ(ComputeParamAtLength(Missile(0, 0, 0, 0), 5, 10), 5);
}

TEST(ComputeQuadraticRoots, EveryShape)
{
	double r[2];
	EXPECT_EQ(ComputeQuadraticRoots(0, 0, 5, r), 0);
	ASSERT_EQ(ComputeQuadraticRoots(0, 2, -6, r), 1);
	EXPECT_NEAR(r[0], 3, kTol);
	EXPECT_EQ(ComputeQuadraticRoots(1, 0, 4, r), 0);
	ASSERT_EQ(ComputeQuadraticRoots(1, -5, 6, r), 2);
	EXPECT_NEAR(std::fmin(r[0], r[1]), 2, kTol);
	EXPECT_NEAR(std::fmax(r[0], r[1]), 3, kTol);
	ASSERT_EQ(ComputeQuadraticRoots(1, 5, 6, r), 2);
	EXPECT_NEAR(std::fmin(r[0], r[1]), -3, kTol);
	EXPECT_NEAR(std::fmax(r[0], r[1]), -2, kTol);
	ASSERT_EQ(ComputeQuadraticRoots(2, 0, 0, r), 1);
	EXPECT_NEAR(r[0], 0, kTol);
}

// [MGOOOOOO] The column of a 16-high box at each height in a room from 0 to 128 with a solid 3D floor from 64 to 96.
TEST(ComputeMaterial, EachKind)
{
	Cell c = Room(0, 0, 128);
	c.slabs.push_back({ Flat(64), Flat(96) });
	EXPECT_EQ(ComputeMaterial(Void(0), 0, 0, 32, 16), MAT_Void);
	EXPECT_EQ(ComputeMaterial(c, 0, 0, -4, 16), MAT_Floor);
	EXPECT_EQ(ComputeMaterial(c, 0, 0, 120, 16), MAT_Ceiling);
	EXPECT_EQ(ComputeMaterial(c, 0, 0, 56, 16), MAT_Slab);
	EXPECT_EQ(ComputeMaterial(c, 0, 0, 48, 16), MAT_Open);
	EXPECT_EQ(ComputeMaterial(c, 0, 0, 96, 16), MAT_Open);
	EXPECT_EQ(ComputeMaterial(c, 0, 0, 0, 16), MAT_Open);
}

TEST(ComputeWhollyInside, EachKind)
{
	Cell c = Room(0, 0, 128);
	c.slabs.push_back({ Flat(64), Flat(96) });
	EXPECT_TRUE(ComputeWhollyInside(Void(0), 0, 0, 32, 16));
	EXPECT_TRUE(ComputeWhollyInside(c, 0, 0, -16, 16));
	EXPECT_FALSE(ComputeWhollyInside(c, 0, 0, -15, 16));
	EXPECT_TRUE(ComputeWhollyInside(c, 0, 0, 128, 16));
	EXPECT_TRUE(ComputeWhollyInside(c, 0, 0, 70, 16));
	EXPECT_FALSE(ComputeWhollyInside(c, 0, 0, 90, 16));
	EXPECT_FALSE(ComputeWhollyInside(c, 0, 0, 32, 16));
}

// [MGOOOOOO] Through a one-sided wall: open, the void it crosses (a wall face each way), then open again.
TEST(ComputeSegments, WallIsVoidBetweenTwoWallFaces)
{
	const std::vector<Segment> s = ComputeSegments(Missile(0, 32, 10, 0), Wall64(), -1, 20);
	ASSERT_EQ(s.size(), 3u);
	EXPECT_EQ(s[0].material, MAT_Open);
	EXPECT_EQ(s[0].face.surface, SURF_None);
	EXPECT_EQ(s[1].material, MAT_Void);
	EXPECT_TRUE(s[1].wholly);
	EXPECT_NEAR(s[1].u0, 1.2, kTol);
	EXPECT_EQ(s[1].face.surface, SURF_Wall);
	EXPECT_EQ(s[1].face.nx, 1);
	EXPECT_EQ(s[2].material, MAT_Open);
	EXPECT_NEAR(s[2].u0, 7.6, kTol);
	EXPECT_EQ(s[2].face.surface, SURF_Wall);
	EXPECT_NEAR(s[2].u1, 20, kTol);
}

// [MGOOOOOO] Straight up through a 3D floor: its bottom met by the box's top, wholly inside, its top cleared by the box's bottom.
TEST(ComputeSegments, SlabPlanesBoundTheColumn)
{
	Cell c = Room(0, 0, 256);
	c.slabs.push_back({ Flat(64), Flat(96) });
	const std::vector<Segment> s = ComputeSegments(Missile(0, 40, 0, 10), { c }, -1, 20);
	ASSERT_EQ(s.size(), 5u);
	EXPECT_NEAR(s[1].u0, 0.8, kTol);
	EXPECT_EQ(s[1].material, MAT_Slab);
	EXPECT_FALSE(s[1].wholly);
	EXPECT_EQ(s[1].face.surface, SURF_3DFloor);
	EXPECT_NEAR(s[1].face.nz, 1, kTol);
	EXPECT_NEAR(s[2].u0, 2.4, kTol);
	EXPECT_TRUE(s[2].wholly);
	EXPECT_NEAR(s[3].u0, 4.0, kTol);
	EXPECT_FALSE(s[3].wholly);
	EXPECT_NEAR(s[4].u0, 5.6, kTol);
	EXPECT_EQ(s[4].material, MAT_Open);
	EXPECT_EQ(s[4].face.surface, SURF_3DFloor);
}

// [MGOOOOOO] A line into a 3D floor at the box's height is a 3D floor face, and so is the line out of it.
TEST(ComputeSegments, LineIntoA3DFloorIsA3DFloorFace)
{
	Cell slab = Room(1.2, 0, 128);
	slab.slabs.push_back({ Flat(0), Flat(100) });
	const std::vector<Segment> s = ComputeSegments(Missile(0, 32, 10, 0), { Room(0, 0, 128), slab, Room(4, 0, 128) }, -1, 10);
	ASSERT_EQ(s.size(), 3u);
	EXPECT_EQ(s[1].material, MAT_Slab);
	EXPECT_EQ(s[1].face.surface, SURF_3DFloor);
	EXPECT_EQ(s[2].face.surface, SURF_3DFloor);
}

// [MGOOOOOO] A floor face is sealed under a sky, and so is a ceiling face under one.
TEST(ComputeSegments, SkyPlanesAreSealed)
{
	Cell c = Room(0, 0, 64);
	c.skyFloor = true;
	std::vector<Segment> down = ComputeSegments(Missile(0, 8, 0, -10), { c }, -1, 5);
	ASSERT_GE(down.size(), 2u);
	EXPECT_EQ(down[1].face.surface, SURF_Floor);
	EXPECT_TRUE(down[1].face.sealed);
	c.skyFloor = false;
	c.skyCeiling = true;
	std::vector<Segment> up = ComputeSegments(Missile(0, 40, 0, 10), { c }, -1, 5);
	ASSERT_GE(up.size(), 2u);
	EXPECT_EQ(up[1].face.surface, SURF_Ceiling);
	EXPECT_TRUE(up[1].face.sealed);
}

// [MGOOOOOO] A line into the space over a sky ceiling or under a sky floor is sealed too, as a missile there vanishes rather than burrows.
TEST(ComputeSegments, LinesIntoTheSkyAreSealed)
{
	Cell low = Room(1.2, 0, 24);
	low.skyCeiling = true;
	const std::vector<Segment> over = ComputeSegments(Missile(0, 32, 10, 0), { Room(0, 0, 128), low }, -1, 5);
	ASSERT_EQ(over.size(), 2u);
	EXPECT_EQ(over[1].material, MAT_Ceiling);
	EXPECT_TRUE(over[1].face.sealed);
	Cell high = Room(1.2, 64, 128);
	high.skyFloor = true;
	const std::vector<Segment> under = ComputeSegments(Missile(0, 32, 10, 0), { Room(0, 0, 128), high }, -1, 5);
	ASSERT_EQ(under.size(), 2u);
	EXPECT_EQ(under[1].material, MAT_Floor);
	EXPECT_TRUE(under[1].face.sealed);
	EXPECT_FALSE(ComputeSegments(Missile(0, 32, 10, 0), { Room(0, 0, 128), Room(1.2, 64, 128) }, -1, 5)[1].face.sealed);
	EXPECT_FALSE(ComputeSegments(Missile(0, 32, 10, 0), { Room(0, 0, 128), Room(1.2, 0, 24) }, -1, 5)[1].face.sealed);
}

// [MGOOOOOO] A 3D floor whose top is level with the floor: the two planes give one boundary, named for the floor entered.
TEST(ComputeSegments, CoincidentPlanesMakeOneBoundary)
{
	Cell c = Room(0, 0, 128);
	c.slabs.push_back({ Flat(-32), Flat(0) });
	const std::vector<Segment> s = ComputeSegments(Missile(0, 8, 0, -10), { c }, -1, 3);
	ASSERT_GE(s.size(), 2u);
	EXPECT_NEAR(s[1].u0, 0.8, kTol);
	EXPECT_EQ(s[1].material, MAT_Floor);
	EXPECT_EQ(s[1].face.surface, SURF_Floor);
}

// [MGOOOOOO] Cells handed over out of order: one starting before the analysis is not a line crossed, so its stretch has no face.
TEST(ComputeSegments, CellBeforeTheStartIsNoCrossing)
{
	const std::vector<Segment> s = ComputeSegments(Missile(0, 32, 10, 0), { Room(0, 0, 128), Void(5), Room(-2, 100, 200) }, -1, 10);
	ASSERT_EQ(s.size(), 2u);
	EXPECT_EQ(s[1].material, MAT_Floor);
	EXPECT_EQ(s[1].face.surface, SURF_None);
}

TEST(ComputeCellAt, LastStartingAtOrBefore)
{
	const std::vector<Cell> c = Wall64();
	EXPECT_EQ(ComputeCellAt(c, -1), 0u);
	EXPECT_EQ(ComputeCellAt(c, 1.2), 1u);
	EXPECT_EQ(ComputeCellAt(c, 7.5), 1u);
	EXPECT_EQ(ComputeCellAt(c, 50), 2u);
}

// [MGOOOOOO] The box's corners, not just its centre, must clear a floor sloping across its path.
TEST(ComputeBoxFits, CornersCount)
{
	const Flight f = Missile(0, 32, 10, 0);
	Cell c = Room(0, 0, 128);
	EXPECT_TRUE(ComputeBoxFits(f, c, 0));
	EXPECT_FALSE(ComputeBoxFits(f, Void(0), 0));
	c.floor.b = 1;
	c.floor.c = 26;
	EXPECT_FALSE(ComputeBoxFits(f, c, 0));
	c.floor = Flat(0);
	c.ceiling = Flat(40);
	EXPECT_FALSE(ComputeBoxFits(f, c, 0));
	c.ceiling = Flat(128);
	c.slabs.push_back({ Flat(40), Flat(60) });
	EXPECT_FALSE(ComputeBoxFits(f, c, 0));
	c.slabs[0] = { Flat(48), Flat(60) };
	EXPECT_TRUE(ComputeBoxFits(f, c, 0));
}

// [MGOOOOOO] A line takes the box's half-width across it over its speed across it; a plane, none; a line it runs along, forever.
TEST(ComputeFaceClearance, LinesOnly)
{
	const Flight f = Missile(0, 32, 10, 0);
	Face none;
	EXPECT_EQ(ComputeFaceClearance(f, none), 0);
	Face wall;
	wall.surface = SURF_Wall;
	wall.nx = 1;
	EXPECT_NEAR(ComputeFaceClearance(f, wall), 0.8, kTol);
	wall.nx = std::sqrt(0.5);
	wall.ny = std::sqrt(0.5);
	EXPECT_NEAR(ComputeFaceClearance(f, wall), 8 * 2 * std::sqrt(0.5) / (10 * std::sqrt(0.5)), kTol);
	wall.nx = 0;
	wall.ny = 1;
	EXPECT_GT(ComputeFaceClearance(f, wall), 1e20);
	Face floor;
	floor.surface = SURF_Floor;
	floor.nz = 1;
	EXPECT_EQ(ComputeFaceClearance(f, floor), 0);
}

TEST(ComputeBudget, CapAndUsed)
{
	Request r;
	EXPECT_EQ(ComputeBudget(r), TRACE_CAP);
	r.maxDistance = 100;
	r.distanceUsed = 30;
	EXPECT_EQ(ComputeBudget(r), 70);
	r.maxDistance = 100000;
	r.distanceUsed = 0;
	EXPECT_EQ(ComputeBudget(r), TRACE_CAP);
	r.maxDistance = 10;
	r.distanceUsed = 30;
	EXPECT_EQ(ComputeBudget(r), 0);
}

// [MGOOOOOO] The reach covers the way to a face it may still touch, the budget, a tic of travel and twice the box's size, plus a margin.
TEST(ComputeTraceReach, BudgetPlusRoom)
{
	const Flight f = Missile(0, 32, 10, 0);
	EXPECT_NEAR(ComputeTraceReach(f, Asks(SURF_All, 64)), TOUCH_TICS + (64 + 10 + 48 + 32) / 10.0, kTol);
	// [MGOOOOOO] A probe looking further ahead reaches that much further.
	Request probe = Asks(SURF_All, 64);
	probe.approach = 30;
	EXPECT_NEAR(ComputeTraceReach(f, probe), 30 + (64 + 10 + 48 + 32) / 10.0, kTol);
	// [MGOOOOOO] A re-trace reaches on from where it is, with what it has left.
	Request r = Asks(SURF_All, 64);
	r.alreadyInside = true;
	r.startU = 4;
	r.distanceUsed = 28;
	EXPECT_NEAR(ComputeTraceReach(f, r), 4 + (36 + 10 + 48 + 32) / 10.0, kTol);
}

// [MGOOOOOO] The 64-thick wall: in once the box is wholly past the near face, out from when it reaches the far one, free a box-width later.
TEST(ComputeBurrowPath, TunnelThroughAWall)
{
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), Wall64(), 20, Asks(SURF_Wall, 64));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_EQ(p.entrySurface, SURF_Wall);
	EXPECT_EQ(p.exitSurface, SURF_Wall);
	EXPECT_NEAR(p.uEntry, 1.2, kTol);
	EXPECT_NEAR(p.uIn, 2.0, kTol);
	EXPECT_NEAR(p.uOutStart, 6.8, kTol);
	EXPECT_NEAR(p.uExit, 7.6, kTol);
	EXPECT_NEAR(p.uOut, 8.5, kTol);
}

// [MGOOOOOO] Where the map says the box has no room yet (a line beside its path), it comes out at the first spot past that the map allows.
TEST(ComputeBurrowPath, WayOutWhereTheMapHasRoom)
{
	Request r = Asks(SURF_Wall, 64);
	r.roomAt = [](double u) { return u >= 9.05; };
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), Wall64(), 20, r);
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_NEAR(p.uOutStart, 6.8, kTol);
	EXPECT_NEAR(p.uOut, 9.1, kTol);
}

// [MGOOOOOO] A way out the map never has room in (a corridor narrower than the box) is no way out at all.
TEST(ComputeBurrowPath, NoRoomAnywhereIsADeadEnd)
{
	Request r = Asks(SURF_Wall, 64);
	r.roomAt = [](double) { return false; };
	EXPECT_EQ(ComputeBurrowPath(Missile(0, 32, 10, 0), Wall64(), 20, r).outcome, OUT_DeadEnd);
}

// [MGOOOOOO] A BurrowDistance short of the wall's thickness is a dead end there, the box already wholly in.
TEST(ComputeBurrowPath, TooThickIsADeadEnd)
{
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), Wall64(), 20, Asks(SURF_Wall, 32));
	EXPECT_EQ(p.outcome, OUT_DeadEnd);
	EXPECT_NEAR(p.uIn, 2.0, kTol);
	EXPECT_NEAR(p.uOutStart, 4.4, kTol);
	EXPECT_NEAR(p.uOut, 4.4, kTol);
}

// [MGOOOOOO] A dead end shorter than the box's own way in stops it part way in.
TEST(ComputeBurrowPath, DeadEndBeforeWhollyIn)
{
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), Wall64(), 20, Asks(SURF_Wall, 4));
	EXPECT_EQ(p.outcome, OUT_DeadEnd);
	EXPECT_NEAR(p.uIn, 1.6, kTol);
	EXPECT_NEAR(p.uOut, 1.6, kTol);
}

// [MGOOOOOO] Solid to the end of the trace is a dead end at the trace's end.
TEST(ComputeBurrowPath, SolidToTheEndOfTheTrace)
{
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), { Room(0, 0, 128), Void(1.2) }, 10, Asks(SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_DeadEnd);
	EXPECT_NEAR(p.uOut, 10, kTol);
}

// [MGOOOOOO] Straight down into a floor: it meets the floor at once and never comes out.
TEST(ComputeBurrowPath, StraightDownIsADeadEnd)
{
	const Plan p = ComputeBurrowPath(Missile(0, 0, 0, -10), { Room(0, 0, 128) }, 20, Asks(SURF_Floor, 64));
	EXPECT_EQ(p.outcome, OUT_DeadEnd);
	EXPECT_EQ(p.entrySurface, SURF_Floor);
	EXPECT_NEAR(p.uEntry, 0, kTol);
	EXPECT_NEAR(p.uIn, 1.6, kTol);
	EXPECT_NEAR(p.uOut, 6.4, kTol);
}

// [MGOOOOOO] Into a raised block's top and out of its side: a floor face in, a wall face out.
TEST(ComputeBurrowPath, TopOfABlockOutOfItsSide)
{
	const Flight f = Missile(0, 64, 10, -5);
	const std::vector<Cell> cells = { Room(0, 64, 256), Room(4, 0, 256) };
	const Plan p = ComputeBurrowPath(f, cells, 20, Asks(SURF_Floor | SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_EQ(p.entrySurface, SURF_Floor);
	EXPECT_EQ(p.exitSurface, SURF_Wall);
	EXPECT_NEAR(p.uIn, 3.2, kTol);
	EXPECT_NEAR(p.uOutStart, 3.2, kTol);
	EXPECT_NEAR(p.uExit, 4, kTol);
	EXPECT_NEAR(p.uOut, 4.8 + 1 / std::sqrt(125.0), kTol);
	const Plan floorsOnly = ComputeBurrowPath(f, cells, 20, Asks(SURF_Floor));
	EXPECT_EQ(floorsOnly.outcome, OUT_Refused);
	EXPECT_EQ(floorsOnly.exitSurface, SURF_Wall);
	const Plan wallsOnly = ComputeBurrowPath(f, cells, 20, Asks(SURF_Wall));
	EXPECT_EQ(wallsOnly.outcome, OUT_Refused);
	EXPECT_EQ(wallsOnly.entrySurface, SURF_Floor);
}

// [MGOOOOOO] Straight up through a 3D floor, in through its bottom and out through its top.
TEST(ComputeBurrowPath, ThroughA3DFloor)
{
	Cell c = Room(0, 0, 256);
	c.slabs.push_back({ Flat(64), Flat(96) });
	const Plan p = ComputeBurrowPath(Missile(0, 40, 0, 10), { c }, 20, Asks(SURF_3DFloor));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_EQ(p.entrySurface, SURF_3DFloor);
	EXPECT_EQ(p.exitSurface, SURF_3DFloor);
	EXPECT_NEAR(p.uIn, 2.4, kTol);
	EXPECT_NEAR(p.uOutStart, 4.0, kTol);
	EXPECT_NEAR(p.uOut, 5.7, kTol);
	EXPECT_EQ(ComputeBurrowPath(Missile(0, 40, 0, 10), { c }, 20, Asks(SURF_All & ~SURF_3DFloor)).outcome, OUT_Refused);
}

// [MGOOOOOO] An 8-thick wall is thinner than the box: in and out meet in the middle.
TEST(ComputeBurrowPath, ThinWallMeetsInTheMiddle)
{
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), { Room(0, 0, 128), Void(1.2), Room(2.0, 0, 128) }, 20, Asks(SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_NEAR(p.uIn, 1.6, kTol);
	EXPECT_NEAR(p.uOutStart, 1.6, kTol);
	EXPECT_NEAR(p.uOut, 2.9, kTol);
}

// [MGOOOOOO] A step lower than the box's middle still stops it; never wholly inside, it comes out from halfway.
TEST(ComputeBurrowPath, LowStepIsAWall)
{
	const Plan p = ComputeBurrowPath(Missile(0, 4, 10, 0), { Room(0, 0, 128), Room(1.2, 12, 128), Room(4.0, 0, 128) }, 20, Asks(SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_EQ(p.entrySurface, SURF_Wall);
	EXPECT_NEAR(p.uIn, 2.6, kTol);
	EXPECT_NEAR(p.uOutStart, 2.6, kTol);
	EXPECT_NEAR(p.uOut, 4.9, kTol);
}

// [MGOOOOOO] A gap narrower than the box between two walls is passed by, and the tunnel runs on through the second.
TEST(ComputeBurrowPath, NarrowGapIsPassedBy)
{
	const std::vector<Cell> cells = { Room(0, 0, 128), Void(1.2), Room(3.2, 0, 128), Void(4.0), Room(6.0, 0, 128) };
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), cells, 20, Asks(SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_NEAR(p.uIn, 2.0, kTol);
	EXPECT_NEAR(p.uOutStart, 5.2, kTol);
	EXPECT_NEAR(p.uExit, 6.0, kTol);
	EXPECT_NEAR(p.uOut, 6.9, kTol);
	EXPECT_EQ(ComputeBurrowPath(Missile(0, 32, 10, 0), cells, 20, Asks(SURF_Wall, 40)).outcome, OUT_DeadEnd);
}

// [MGOOOOOO] A gap whose floor slopes up under the box's corners has no room, so it is passed by too, or at the trace's end is a dead end.
TEST(ComputeBurrowPath, GapWithNoRoomForTheCorners)
{
	Cell tilted = Room(3.2, 0, 128);
	tilted.floor.b = 1;
	tilted.floor.c = 26;
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), { Room(0, 0, 128), Void(1.2), tilted, Void(5.2), Room(7.2, 0, 128) }, 20, Asks(SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_NEAR(p.uOut, 8.1, kTol);
	const Plan end = ComputeBurrowPath(Missile(0, 32, 10, 0), { Room(0, 0, 128), Void(1.2), tilted }, 10, Asks(SURF_Wall));
	EXPECT_EQ(end.outcome, OUT_DeadEnd);
	EXPECT_NEAR(end.uOut, 10, kTol);
	// [MGOOOOOO] A gap with no room that runs on past the search's 4096 tries is given up on, leaving the dead end at the budget's end.
	const Plan longGap = ComputeBurrowPath(Missile(0, 32, 10, 0), { Room(0, 0, 128), Void(1.2), tilted }, 1000, Asks(SURF_Wall));
	EXPECT_EQ(longGap.outcome, OUT_DeadEnd);
	EXPECT_NEAR(longGap.uOut, 1.2 + 409.6, kTol);
}

// [MGOOOOOO] Wholly in through a thick wall, then a gap too narrow for the box, then a step too low to swallow it: it starts out where it was last wholly in.
TEST(ComputeBurrowPath, LastWhollyInAcrossAGap)
{
	const std::vector<Cell> cells = { Room(0, 0, 128), Void(1.2), Room(5.2, 0, 128), Room(6.0, 40, 128), Room(9.0, 0, 128) };
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), cells, 20, Asks(SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_NEAR(p.uIn, 2.0, kTol);
	EXPECT_NEAR(p.uOutStart, 5.2, kTol);
	EXPECT_NEAR(p.uOut, 9.9, kTol);
}

// [MGOOOOOO] A lobbed shot through the wall: straight it keeps its height, on its arc it comes out lower, and a thicker wall it dives under the floor beyond.
TEST(ComputeBurrowPath, GravityArc)
{
	const std::vector<Cell> cells = { Room(0, 0, 128), Void(1.2), Room(7.6, 0, 128) };
	const Plan straight = ComputeBurrowPath(Missile(0, 32, 10, 0), cells, 30, Asks(SURF_Wall));
	const Plan arc = ComputeBurrowPath(Missile(0, 32, 10, 0, 0.5), cells, 30, Asks(SURF_Wall));
	EXPECT_EQ(straight.outcome, OUT_Tunnel);
	EXPECT_EQ(arc.outcome, OUT_Tunnel);
	EXPECT_NEAR(arc.uOut, ComputeParamAtLength(Missile(0, 32, 10, 0, 0.5), 8.4, 1), 1e-6);
	const std::vector<Cell> thick = { Room(0, 0, 128), Void(1.2), Room(12, 0, 128) };
	EXPECT_EQ(ComputeBurrowPath(Missile(0, 32, 10, 0), thick, 40, Asks(SURF_Wall)).outcome, OUT_Tunnel);
	EXPECT_EQ(ComputeBurrowPath(Missile(0, 32, 10, 0, 1), thick, 40, Asks(SURF_Wall)).outcome, OUT_DeadEnd);
}

// [MGOOOOOO] A burrow-proof face refuses it: the face it would enter, a line inside the solid, or the face it would leave.
TEST(ComputeBurrowPath, BurrowProofFaces)
{
	const Flight f = Missile(0, 32, 10, 0);
	std::vector<Cell> entry = Wall64();
	entry[1].sealed = true;
	EXPECT_EQ(ComputeBurrowPath(f, entry, 20, Asks(SURF_Wall)).outcome, OUT_Refused);
	std::vector<Cell> inside = { Room(0, 0, 128), Void(1.2), Void(4), Room(7.6, 0, 128) };
	inside[2].sealed = true;
	EXPECT_EQ(ComputeBurrowPath(f, inside, 20, Asks(SURF_Wall)).outcome, OUT_Refused);
	EXPECT_EQ(ComputeBurrowPath(f, inside, 20, Asks(SURF_Wall, 16)).outcome, OUT_DeadEnd);
	EXPECT_EQ(ComputeBurrowPath(f, inside, 20, Asks(SURF_Wall, 40)).outcome, OUT_Refused);
	std::vector<Cell> exit = Wall64();
	exit[2].sealed = true;
	const Plan p = ComputeBurrowPath(f, exit, 20, Asks(SURF_Wall));
	EXPECT_EQ(p.outcome, OUT_Refused);
	EXPECT_EQ(p.exitSurface, SURF_Wall);
}

// [MGOOOOOO] A sky it would only meet after coming out is no concern of the burrow.
TEST(ComputeBurrowPath, SealBeyondTheExitIsIgnored)
{
	Cell skyLedge = Room(15, 64, 128);
	skyLedge.skyFloor = true;
	std::vector<Cell> cells = Wall64();
	cells.push_back(skyLedge);
	EXPECT_EQ(ComputeBurrowPath(Missile(0, 32, 10, 0), cells, 20, Asks(SURF_Wall)).outcome, OUT_Tunnel);
}

// [MGOOOOOO] A sky floor is never entered, and a burrow never comes up through one.
TEST(ComputeBurrowPath, NeverThroughTheSky)
{
	Cell sky = Room(0, 0, 128);
	sky.skyFloor = true;
	EXPECT_EQ(ComputeBurrowPath(Missile(0, 0, 0, -10), { sky }, 20, Asks(SURF_Floor)).outcome, OUT_Refused);
	Request up = Asks(SURF_Floor);
	up.alreadyInside = true;
	EXPECT_EQ(ComputeBurrowPath(Missile(0, -40, 0, 10), { sky }, 20, up).outcome, OUT_Refused);
}

// [MGOOOOOO] Nothing solid ahead, nothing given to trace, or a wall too far ahead to be what it hit.
TEST(ComputeBurrowPath, NothingSolid)
{
	const Flight f = Missile(0, 32, 10, 0);
	EXPECT_EQ(ComputeBurrowPath(f, { Room(0, 0, 128) }, 20, Asks(SURF_All)).outcome, OUT_NothingSolid);
	EXPECT_EQ(ComputeBurrowPath(f, {}, 20, Asks(SURF_All)).outcome, OUT_NothingSolid);
	EXPECT_EQ(ComputeBurrowPath(f, Wall64(), 0, Asks(SURF_All)).outcome, OUT_NothingSolid);
	const Plan far = ComputeBurrowPath(f, { Room(0, 0, 128), Void(10) }, 20, Asks(SURF_All));
	EXPECT_EQ(far.outcome, OUT_NothingSolid);
	EXPECT_EQ(far.entrySurface, SURF_Wall);
	// [MGOOOOOO] A probe looking 10 tics ahead does reach it, and finds no way out.
	Request probe = Asks(SURF_All);
	probe.approach = 10;
	EXPECT_EQ(ComputeBurrowPath(f, { Room(0, 0, 128), Void(10) }, 20, probe).outcome, OUT_DeadEnd);
	Request inside = Asks(SURF_All);
	inside.alreadyInside = true;
	EXPECT_EQ(ComputeBurrowPath(f, { Room(0, 0, 128) }, 1e-6, inside).outcome, OUT_NothingSolid);
}

// [MGOOOOOO] Already in the floor when the trace starts, without saying so: refused.
TEST(ComputeBurrowPath, StartingInsideUnannouncedIsRefused)
{
	EXPECT_EQ(ComputeBurrowPath(Missile(0, -40, 10, 0), { Room(0, 0, 128) }, 20, Asks(SURF_All)).outcome, OUT_Refused);
}

// [MGOOOOOO] A re-trace from inside the wall: in already, out through the far face.
TEST(ComputeBurrowPath, RetraceFromInside)
{
	Request r = Asks(SURF_Wall);
	r.alreadyInside = true;
	const Flight f = Missile(0, 32, 10, 0);
	const Plan p = ComputeBurrowPath(f, { Void(0), Room(3, 0, 128) }, 20, r);
	EXPECT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_EQ(p.uIn, 0);
	EXPECT_NEAR(p.uOutStart, 2.2, kTol);
	EXPECT_NEAR(p.uOut, 3.9, kTol);
	const Plan partial = ComputeBurrowPath(Missile(0, 4, 10, 0), { Room(0, 12, 128), Room(3, 0, 128) }, 20, r);
	EXPECT_EQ(partial.outcome, OUT_Tunnel);
	EXPECT_EQ(partial.uOutStart, 0);
	const Plan clear = ComputeBurrowPath(f, { Room(0, 0, 128) }, 20, r);
	EXPECT_EQ(clear.outcome, OUT_Tunnel);
	EXPECT_EQ(clear.exitSurface, SURF_None);
	EXPECT_NEAR(clear.uOut, 0.1, kTol);
	r.distanceUsed = 4096;
	EXPECT_EQ(ComputeBurrowPath(f, { Void(0), Room(3, 0, 128) }, 20, r).outcome, OUT_DeadEnd);
}

// [MGOOOOOO] Halfway through the wall its way out was closed by a door: the same path, walked again from where it is, runs on through the door to the room past it.
TEST(ComputeBurrowPath, RetraceFromMidPath)
{
	Request r = Asks(SURF_Wall);
	r.alreadyInside = true;
	r.startU = 4;
	const Flight f = Missile(0, 32, 10, 0);
	const Plan open = ComputeBurrowPath(f, Wall64(), 20, r);
	EXPECT_EQ(open.outcome, OUT_Tunnel);
	EXPECT_EQ(open.uIn, 4);
	EXPECT_NEAR(open.uOutStart, 6.8, kTol);
	EXPECT_NEAR(open.uOut, 8.5, kTol);
	const Plan shut = ComputeBurrowPath(f, { Room(0, 0, 128), Void(1.2), Room(7.6, 0, 0), Room(10, 0, 128) }, 20, r);
	EXPECT_EQ(shut.outcome, OUT_Tunnel);
	EXPECT_NEAR(shut.uExit, 10, kTol);
	EXPECT_NEAR(shut.uOut, 10.9, kTol);
	r.distanceUsed = 4096 - 20;
	const Plan spent = ComputeBurrowPath(f, { Room(0, 0, 128), Void(1.2), Room(7.6, 0, 0), Room(10, 0, 128) }, 20, r);
	EXPECT_EQ(spent.outcome, OUT_DeadEnd);
	EXPECT_NEAR(spent.uOut, 6, kTol);
}

Plan WallPlan()
{
	return ComputeBurrowPath(Missile(0, 32, 10, 0), Wall64(), 20, Asks(SURF_Wall));
}

// [MGOOOOOO] Times of 0 move at flight speed throughout, so the timeline is the path itself.
TEST(ComputeBurrowSchedule, FlightSpeed)
{
	const Timeline tl = ComputeBurrowSchedule(WallPlan(), 0, 0);
	EXPECT_NEAR(tl.tIn, 2.0, kTol);
	EXPECT_NEAR(tl.tOutStart, 6.8, kTol);
	EXPECT_NEAR(tl.tOut, 8.5, kTol);
}

// [MGOOOOOO] Slow in, fast out: 20 tics to sink in, flight speed across, 3 tics to come out.
TEST(ComputeBurrowSchedule, AuthorsTimes)
{
	const Timeline tl = ComputeBurrowSchedule(WallPlan(), 20, 3);
	EXPECT_NEAR(tl.tIn, 20, kTol);
	EXPECT_NEAR(tl.tOutStart, 24.8, kTol);
	EXPECT_NEAR(tl.tOut, 27.8, kTol);
}

// [MGOOOOOO] A dead end ends when it stops; an exit time never applies.
TEST(ComputeBurrowSchedule, DeadEndHasNoWayOut)
{
	const Plan p = ComputeBurrowPath(Missile(0, 32, 10, 0), Wall64(), 20, Asks(SURF_Wall, 32));
	const Timeline tl = ComputeBurrowSchedule(p, 0, 5);
	EXPECT_NEAR(tl.tOut, tl.tOutStart, kTol);
}

TEST(ComputeBurrowStep, EachPhase)
{
	const Plan p = WallPlan();
	const Timeline tl = ComputeBurrowSchedule(p, 20, 3);
	EXPECT_EQ(ComputeBurrowStep(p, tl, -1), 0);
	EXPECT_NEAR(ComputeBurrowStep(p, tl, 10), 1.0, kTol);
	EXPECT_NEAR(ComputeBurrowStep(p, tl, 22), 4.0, kTol);
	EXPECT_NEAR(ComputeBurrowStep(p, tl, 26.3), 6.8 + 1.7 / 2, kTol);
	EXPECT_NEAR(ComputeBurrowStep(p, tl, 40), 8.5, kTol);
	const Timeline fast = ComputeBurrowSchedule(p, 0, 0);
	EXPECT_NEAR(ComputeBurrowStep(p, fast, 1), 1, kTol);
}

TEST(ComputeBurrowPhase, EachPhase)
{
	const Timeline tl = ComputeBurrowSchedule(WallPlan(), 20, 3);
	EXPECT_EQ(ComputeBurrowPhase(tl, 0), PHASE_Entering);
	EXPECT_EQ(ComputeBurrowPhase(tl, 21), PHASE_Inside);
	EXPECT_EQ(ComputeBurrowPhase(tl, 25), PHASE_Emerging);
	EXPECT_EQ(ComputeBurrowPhase(tl, 28), PHASE_None);
}

// [MGOOOOOO] Depth is measured from the face it entered, then back from the face it leaves.
TEST(ComputeBurrowDepth, FromTheFaceInUse)
{
	const Flight f = Missile(0, 32, 10, 0);
	const Plan p = WallPlan();
	EXPECT_NEAR(ComputeBurrowDepth(f, p, PHASE_Entering, 1.0), -2, kTol);
	EXPECT_NEAR(ComputeBurrowDepth(f, p, PHASE_Inside, 4.2), 30, kTol);
	EXPECT_NEAR(ComputeBurrowDepth(f, p, PHASE_Emerging, 7.0), 6, kTol);
	EXPECT_NEAR(ComputeBurrowDepth(f, p, PHASE_Emerging, 8.0), -4, kTol);
	EXPECT_EQ(ComputeBurrowDepth(f, p, PHASE_None, 8.0), 0);
}

// [MGOOOOOO] Inside too, for a missile longer than a gap it crosses has part of itself out in it.
TEST(ComputeBurrowChecksThings, InEveryPhaseOfARun)
{
	EXPECT_TRUE(ComputeBurrowChecksThings(PHASE_Entering, true, false));
	EXPECT_TRUE(ComputeBurrowChecksThings(PHASE_Inside, true, false));
	EXPECT_TRUE(ComputeBurrowChecksThings(PHASE_Emerging, true, false));
	EXPECT_FALSE(ComputeBurrowChecksThings(PHASE_None, true, true));
}

// [MGOOOOOO] A client walks a run's touches only for a ripper, whose rips (its Rip state, blood and counts) it runs itself as in flight; only the server strikes.
TEST(ComputeBurrowChecksThings, OnAClientOnlyForARipper)
{
	EXPECT_TRUE(ComputeBurrowChecksThings(PHASE_Inside, false, true));
	EXPECT_TRUE(ComputeBurrowChecksThings(PHASE_Emerging, false, true));
	EXPECT_FALSE(ComputeBurrowChecksThings(PHASE_Inside, false, false));
	EXPECT_FALSE(ComputeBurrowChecksThings(PHASE_None, false, true));
}

// [MGOOOOOO] A mirror flying at a 64 wall stops there only when the server's missile would: refused by the face, or too short a BurrowDistance without +BURROWDEADENDS.
TEST(ComputeStoppedAhead, AFaceItDoesNotGetThrough)
{
	const Flight f = Missile(0, 32, 10, 0);
	EXPECT_FALSE(ComputeStoppedAhead(f, Wall64(), 20, Asks(SURF_Wall, 64), false));
	EXPECT_TRUE(ComputeStoppedAhead(f, Wall64(), 20, Asks(SURF_Floor, 64), false));
	EXPECT_TRUE(ComputeStoppedAhead(f, Wall64(), 20, Asks(SURF_None, 64), false));
	EXPECT_TRUE(ComputeStoppedAhead(f, Wall64(), 20, Asks(SURF_Wall, 32), false));
	EXPECT_FALSE(ComputeStoppedAhead(f, Wall64(), 20, Asks(SURF_Wall, 32), true));
}

// [MGOOOOOO] A tunnel, or a dead end it may dig, is entered by anyone; else the deciding side and a bouncer do nothing, and a client holds a server's missile at the face.
TEST(ComputeEntry, BurrowHoldOrNothing)
{
	for (const bool authority : { false, true })
	{
		for (const bool bounces : { false, true })
		{
			EXPECT_EQ(ComputeEntry(OUT_Tunnel, false, authority, bounces), ENTRY_Burrow);
			EXPECT_EQ(ComputeEntry(OUT_DeadEnd, true, authority, bounces), ENTRY_Burrow);
			const Entry stopped = (authority || bounces) ? ENTRY_None : ENTRY_Hold;
			EXPECT_EQ(ComputeEntry(OUT_DeadEnd, false, authority, bounces), stopped);
			EXPECT_EQ(ComputeEntry(OUT_Refused, true, authority, bounces), stopped);
			EXPECT_EQ(ComputeEntry(OUT_NothingSolid, true, authority, bounces), stopped);
		}
	}
}

// [MGOOOOOO] Nothing within its look-ahead (the box touches Wall64's face 0.4 tics on), nothing solid at all, no cells, or a path starting inside the solid (the server's mid-run): no stop.
TEST(ComputeStoppedAhead, NothingToStopAt)
{
	const Flight f = Missile(0, 32, 10, 0);
	Request soon = Asks(SURF_None, 64);
	soon.approach = 0.3;
	EXPECT_FALSE(ComputeStoppedAhead(f, Wall64(), 20, soon, false));
	EXPECT_FALSE(ComputeStoppedAhead(f, { Room(0, 0, 128) }, 20, Asks(SURF_None), false));
	EXPECT_FALSE(ComputeStoppedAhead(f, {}, 20, Asks(SURF_None), false));
	EXPECT_FALSE(ComputeStoppedAhead(f, { Void(0), Room(5, 0, 128) }, 20, Asks(SURF_None), false));
}

// [MGOOOOOO] Two burrowers pass each other; a burrower and a flier, either way round, meet as any two missiles do.
TEST(ComputeRunsPass, OnlyBothBurrowing)
{
	EXPECT_TRUE(ComputeRunsPass(true, true));
	EXPECT_FALSE(ComputeRunsPass(true, false));
	EXPECT_FALSE(ComputeRunsPass(false, true));
	EXPECT_FALSE(ComputeRunsPass(false, false));
}

// [MGOOOOOO] A 16-high column in a room from 0 to 128: enclosed outside the map, under the floor, over the ceiling, in a closed sector, or with its open height all within solid 3D floors.
TEST(ComputeEnclosed, EachKind)
{
	const Cell room = Room(0, 0, 128);
	EXPECT_TRUE(ComputeEnclosed(Void(0), 0, 0, 32, 16));
	EXPECT_TRUE(ComputeEnclosed(room, 0, 0, -16, 16));
	EXPECT_FALSE(ComputeEnclosed(room, 0, 0, -15, 16));
	EXPECT_TRUE(ComputeEnclosed(room, 0, 0, 128, 16));
	EXPECT_FALSE(ComputeEnclosed(room, 0, 0, 127, 16));
	EXPECT_FALSE(ComputeEnclosed(room, 0, 0, 32, 16));
	EXPECT_TRUE(ComputeEnclosed(Room(0, 64, 64), 0, 0, 56, 16));
	Cell slab = room;
	slab.slabs.push_back({ Flat(64), Flat(96) });
	EXPECT_TRUE(ComputeEnclosed(slab, 0, 0, 70, 16));
	EXPECT_FALSE(ComputeEnclosed(slab, 0, 0, 90, 16));
	EXPECT_FALSE(ComputeEnclosed(slab, 0, 0, 40, 16));
}

// [MGOOOOOO] A slab resting on the floor covers what the floor leaves open, two slabs meeting cover one column between them, and a gap between them is open.
TEST(ComputeEnclosed, SlabsTogether)
{
	Cell onFloor = Room(0, 0, 128);
	onFloor.slabs.push_back({ Flat(0), Flat(64) });
	EXPECT_TRUE(ComputeEnclosed(onFloor, 0, 0, -8, 16));
	Cell meeting = Room(0, 0, 128);
	meeting.slabs.push_back({ Flat(80), Flat(128) });
	meeting.slabs.push_back({ Flat(32), Flat(80) });
	meeting.slabs.push_back({ Flat(100), Flat(110) });
	EXPECT_TRUE(ComputeEnclosed(meeting, 0, 0, 70, 16));
	Cell gap = Room(0, 0, 128);
	gap.slabs.push_back({ Flat(32), Flat(72) });
	gap.slabs.push_back({ Flat(80), Flat(128) });
	EXPECT_FALSE(ComputeEnclosed(gap, 0, 0, 66, 16));
	EXPECT_TRUE(ComputeEnclosed(gap, 0, 0, 56, 16));
}

// [MGOOOOOO] Struck by what stands in a gap it crosses it explodes level with it, and by what is behind its impact or past its way out at those ends of its run.
TEST(ComputeStrikeParam, NearestPointOfTheRun)
{
	const Flight f = Missile(480, 32, 4, 0);
	Plan p;
	p.uOut = 62;
	EXPECT_NEAR(ComputeStrikeParam(f, p, {}, 588, 0, 40), 27, kTol);
	EXPECT_NEAR(ComputeStrikeParam(f, p, {}, 620, 20, 68), 35, kTol);
	EXPECT_NEAR(ComputeStrikeParam(f, p, {}, 400, 0, 40), 0, kTol);
	EXPECT_NEAR(ComputeStrikeParam(f, p, {}, 900, 0, 40), 62, kTol);
}

// [MGOOOOOO] A radius-4 missile heading 70 degrees, and the middle of what stands `right` units right of its path level with its middle u tics in.
Flight Steep()
{
	Flight f;
	f.vx = 10 * std::cos(70 * kPi / 180);
	f.vy = 10 * std::sin(70 * kPi / 180);
	f.radius = 4;
	f.height = 8;
	return f;
}

void BesideThePath(const Flight &f, double u, double right, double &x, double &y)
{
	const double len = std::sqrt(f.vx * f.vx + f.vy * f.vy);
	x = f.vx * u + right * f.vy / len;
	y = f.vy * u - right * f.vx / len;
}

// [MGOOOOOO] The steep path through a one-sided wall whose faces it crosses 3 and 22 tics in.
std::vector<Cell> SteepWall()
{
	return { Room(0, 0, 128), Void(3), Room(22, 0, 128) };
}

// [MGOOOOOO] What stands beside its way out is nearest a point inside the wall: it explodes a hair past the face it leaves, in the open, but no further than its way out.
TEST(ComputeStrikeParam, BesideTheWayOutItExplodesPastTheFace)
{
	const Flight f = Steep();
	Plan p;
	p.uOut = 23.5;
	double x, y;
	BesideThePath(f, 21, 18, x, y);
	EXPECT_NEAR(ComputeStrikeParam(f, p, {}, x, y, 4), 21, 1e-6);
	EXPECT_NEAR(ComputeStrikeParam(f, p, SteepWall(), x, y, 4), 22 + kFaceNudge, 1e-9);
	p.uOut = 22;
	EXPECT_NEAR(ComputeStrikeParam(f, p, SteepWall(), x, y, 4), 22, 1e-9);
}

// [MGOOOOOO] What stands beside the face it entered is struck from short of that face, never from inside the wall.
TEST(ComputeStrikeParam, BesideTheWayInItExplodesShortOfTheFace)
{
	const Flight f = Steep();
	Plan p;
	p.uOut = 23.5;
	double x, y;
	BesideThePath(f, 5, -18, x, y);
	EXPECT_NEAR(ComputeStrikeParam(f, p, {}, x, y, 4), 5, 1e-6);
	EXPECT_NEAR(ComputeStrikeParam(f, p, SteepWall(), x, y, 4), 3 - kFaceNudge, 1e-9);
}

// [MGOOOOOO] A step lower than the box is never wholly in: what stands on it is struck level with it however far along the step, its top in the open.
TEST(ComputeStrikeParam, OnALowStepItExplodesLevelWithIt)
{
	const Flight f = Missile(0, 4, 10, 0);
	const std::vector<Cell> cells = { Room(0, 0, 128), Room(1.2, 12, 128), Room(21.2, 0, 128) };
	const Plan p = ComputeBurrowPath(f, cells, 40, Asks(SURF_Wall, 256));
	ASSERT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_NEAR(ComputeStrikeParam(f, p, cells, 100, 0, 40), 10, kTol);
	EXPECT_NEAR(ComputeStrikeParam(f, p, cells, 150, 0, 40), 15, kTol);
}

// [MGOOOOOO] A wall thinner than the box: what stands past it, touched before the centre is through, is struck level with it, not from the near face.
TEST(ComputeStrikeParam, PastAThinWallItExplodesLevelWithIt)
{
	const Flight f = Missile(0, 32, 10, 0);
	const std::vector<Cell> cells = { Room(0, 0, 128), Void(1.2), Room(2.0, 0, 128) };
	const Plan p = ComputeBurrowPath(f, cells, 20, Asks(SURF_Wall));
	ASSERT_EQ(p.outcome, OUT_Tunnel);
	EXPECT_NEAR(ComputeStrikeParam(f, p, cells, 28, 0, 40), 2.8, kTol);
}

// [MGOOOOOO] Grazing down into a block's top, its top half still in the open: what stands on the block is struck from the nearest point, not where it first touched.
TEST(ComputeStrikeParam, GrazingAFloorItExplodesNearest)
{
	const Flight f = Missile(0, 64, 10, -1);
	const std::vector<Cell> cells = { Room(0, 64, 256), Room(20, 0, 256) };
	Plan p;
	p.uOut = 30;
	EXPECT_NEAR(ComputeStrikeParam(f, p, cells, 60, 0, 92), 1160.0 / 202, kTol);
}

// [MGOOOOOO] Through a closed sector (floor and ceiling meeting) the nearest open point is its far face; with nothing open anywhere it is the nearest of all.
TEST(ComputeStrikeParam, ClosedSectorAndNothingOpen)
{
	const Flight f = Missile(0, 32, 10, 0);
	Plan p;
	p.uOut = 9;
	const std::vector<Cell> door = { Room(0, 0, 128), Room(1.2, 64, 64), Room(7.6, 0, 128) };
	EXPECT_NEAR(ComputeStrikeParam(f, p, door, 70, 30, 40), 7.6 + kFaceNudge, 1e-9);
	EXPECT_NEAR(ComputeStrikeParam(f, p, { Void(0) }, 50, 0, 40), 5, kTol);
}

// [MGOOOOOO] Inside a solid 3D floor its column is enclosed, so what stands over it is struck from where the box clears the slab's top.
TEST(ComputeStrikeParam, ThroughA3DFloorItExplodesAboveIt)
{
	Cell c = Room(0, 0, 256);
	c.slabs.push_back({ Flat(64), Flat(96) });
	const Flight f = Missile(0, 40, 0, 10);
	Plan p;
	p.uOut = 6;
	EXPECT_NEAR(ComputeStrikeParam(f, p, { c }, 24, 0, 88), 4 + kFaceNudge, 1e-5);
}

// [MGOOOOOO] An open stretch narrower than the nudge between two walls keeps the face itself, as a hair further is inside the next wall.
TEST(ComputeStrikeParam, NarrowOpeningKeepsTheFace)
{
	const Flight f = Missile(0, 32, 10, 0);
	Plan p;
	p.uOut = 2;
	const std::vector<Cell> cells = { Room(0, 0, 128), Void(1.0), Room(1.5, 0, 128), Void(1.51) };
	EXPECT_NEAR(ComputeStrikeParam(f, p, cells, 14, 0, 40), 1.5, 1e-9);
}

// [MGOOOOOO] On a gravity arc the nearest point is the one a fine walk along the run finds.
TEST(ComputeStrikeParam, NearestPointOfAnArc)
{
	const Flight f = Missile(0, 0, 4, 6, 0.5);
	Plan p;
	p.uOut = 30;
	double best = 0, bestD = 1e30;
	for (int k = 0; k <= 300000; k++)
	{
		const double u = k * 1e-4;
		double x, y, z;
		ComputeFlightPos(f, u, x, y, z);
		const double d = (x - 40) * (x - 40) + y * y + (z + 8 - 60) * (z + 8 - 60);
		if (d < bestD)
		{
			bestD = d;
			best = u;
		}
	}
	EXPECT_NEAR(ComputeStrikeParam(f, p, {}, 40, 0, 60), best, 1e-3);
}

// [MGOOOOOO] A run with no way out to go to explodes at the impact.
TEST(ComputeStrikeParam, NoRunIsTheImpact)
{
	EXPECT_EQ(ComputeStrikeParam(Missile(0, 0, 4, 0), Plan(), {}, 100, 0, 8), 0);
}

// [MGOOOOOO] A line is a wall; a plane is a floor when the missile is on its upper side and a ceiling when it is below it.
TEST(ComputeFaceSide, FromTheWayThrough)
{
	Face line;
	line.surface = SURF_Wall;
	line.nx = 1;
	EXPECT_EQ(ComputeFaceSide(line, -5, false), SIDE_Wall);
	Face plane;
	plane.surface = SURF_3DFloor;
	plane.nz = 1;
	EXPECT_EQ(ComputeFaceSide(plane, -5, false), SIDE_Floor);
	EXPECT_EQ(ComputeFaceSide(plane, 5, false), SIDE_Ceiling);
	EXPECT_EQ(ComputeFaceSide(plane, 5, true), SIDE_Floor);
	EXPECT_EQ(ComputeFaceSide(plane, -5, true), SIDE_Ceiling);
}

// [MGOOOOOO] The plan names its faces' sides: into a block's top (a floor) and out of its side; up into a 3D floor's underside and out of its top.
TEST(ComputeBurrowPath, SidesForTheStates)
{
	const Plan block = ComputeBurrowPath(Missile(0, 64, 10, -5), { Room(0, 64, 256), Room(4, 0, 256) }, 20, Asks(SURF_All));
	EXPECT_EQ(block.entrySide, SIDE_Floor);
	EXPECT_EQ(block.exitSide, SIDE_Wall);
	Cell c = Room(0, 0, 256);
	c.slabs.push_back({ Flat(64), Flat(96) });
	const Plan slab = ComputeBurrowPath(Missile(0, 40, 0, 10), { c }, 20, Asks(SURF_All));
	EXPECT_EQ(slab.entrySide, SIDE_Ceiling);
	EXPECT_EQ(slab.exitSide, SIDE_Floor);
}

// [MGOOOOOO] A run of the 64-thick wall, 20 tics in and 3 out: sinking in, then coming out, then done and out.
TEST(ComputeRunTic, ThroughTheWall)
{
	const Flight f = Missile(0, 32, 10, 0);
	BurrowRun run = ComputeRunStart(f, WallPlan(), 20, 3);
	EXPECT_EQ(run.t, 0);
	EXPECT_NEAR(run.timeline.tOut, 27.8, kTol);
	run.t = 10;
	RunTic rt = ComputeRunTic(run);
	EXPECT_NEAR(rt.u, 1.0, kTol);
	EXPECT_EQ(rt.phase, PHASE_Entering);
	EXPECT_FALSE(rt.emerging);
	EXPECT_FALSE(rt.finished);
	EXPECT_NEAR(rt.depth, -2, kTol);
	run.t = 26;
	rt = ComputeRunTic(run);
	EXPECT_EQ(rt.phase, PHASE_Emerging);
	EXPECT_TRUE(rt.emerging);
	EXPECT_FALSE(rt.finished);
	run.t = 28;
	rt = ComputeRunTic(run);
	EXPECT_TRUE(rt.finished);
	EXPECT_TRUE(rt.emerging);
	EXPECT_NEAR(rt.u, 8.5, kTol);
}

// [MGOOOOOO] A dead end finishes where it stops and never comes out.
TEST(ComputeRunTic, DeadEndNeverEmerges)
{
	const Flight f = Missile(0, 32, 10, 0);
	BurrowRun run = ComputeRunStart(f, ComputeBurrowPath(f, Wall64(), 20, Asks(SURF_Wall, 32)), 0, 0);
	run.t = 5;
	const RunTic rt = ComputeRunTic(run);
	EXPECT_TRUE(rt.finished);
	EXPECT_FALSE(rt.emerging);
}

// [MGOOOOOO] Back to Spawn only from a Burrow state that no Burrow.Exit state replaced, whatever else the run did.
TEST(ComputeBackToSpawn, ABurrowStateWithNoExitState)
{
	EXPECT_TRUE(ComputeBackToSpawn(RUN_InBurrowState));
	EXPECT_TRUE(ComputeBackToSpawn(RUN_InBurrowState | RUN_ExitChecked));
	EXPECT_FALSE(ComputeBackToSpawn(RUN_InBurrowState | RUN_InExitState));
	EXPECT_FALSE(ComputeBackToSpawn(RUN_InExitState));
	EXPECT_FALSE(ComputeBackToSpawn(0));
	EXPECT_FALSE(ComputeBackToSpawn(RUN_ExitChecked | RUN_DiesInside));
}

TEST(ComputeBurrowSpent, ZeroIsUnlimited)
{
	EXPECT_FALSE(ComputeBurrowSpent(0, 100));
	EXPECT_FALSE(ComputeBurrowSpent(2, 1));
	EXPECT_TRUE(ComputeBurrowSpent(2, 2));
}

// [MGOOOOOO] Without the flag the burrow always goes first, as it does off a surface the bounce flags leave out.
TEST(ComputeBounceGoesFirst, OnlyWithTheFlagAndASurfaceItBouncesOff)
{
	EXPECT_FALSE(ComputeBounceGoesFirst(false, true, 0));
	EXPECT_FALSE(ComputeBounceGoesFirst(true, false, 0));
	EXPECT_TRUE(ComputeBounceGoesFirst(true, true, 0));
}

// [MGOOOOOO] Its last bounce would explode it, so that impact tries the burrow first; an unlimited count (0 or less) never runs out.
TEST(ComputeBounceGoesFirst, NotItsLastBounce)
{
	EXPECT_TRUE(ComputeBounceGoesFirst(true, true, 3));
	EXPECT_TRUE(ComputeBounceGoesFirst(true, true, 2));
	EXPECT_FALSE(ComputeBounceGoesFirst(true, true, 1));
	EXPECT_TRUE(ComputeBounceGoesFirst(true, true, -1));
}

// [MGOOOOOO] A probe moves a unit a tic: east at angle 0, north at a quarter turn, and 45 degrees down at an eighth turn of pitch.
TEST(ComputeProbeFlight, UnitStepAlongAngleAndPitch)
{
	const Flight east = ComputeProbeFlight(5, 6, 7, 16, 56, 0, 0);
	EXPECT_EQ(east.x, 5);
	EXPECT_EQ(east.y, 6);
	EXPECT_EQ(east.z, 7);
	EXPECT_EQ(east.radius, 16);
	EXPECT_EQ(east.height, 56);
	EXPECT_EQ(east.gravity, 0);
	EXPECT_NEAR(east.vx, 1, kTol);
	EXPECT_NEAR(east.vy, 0, kTol);
	EXPECT_NEAR(east.vz, 0, kTol);
	const Flight north = ComputeProbeFlight(0, 0, 0, 8, 16, 0.25, 0);
	EXPECT_NEAR(north.vx, 0, kTol);
	EXPECT_NEAR(north.vy, 1, kTol);
	const Flight down = ComputeProbeFlight(0, 0, 0, 8, 16, 0, 0.125);
	EXPECT_NEAR(down.vx, std::sqrt(0.5), kTol);
	EXPECT_NEAR(down.vz, -std::sqrt(0.5), kTol);
}

// [MGOOOOOO] The distance bounds both how far the face may be and how thick the solid; 0 or past the cap is the cap, and only the four surfaces count.
TEST(ComputeProbeRequest, DistanceIsReachAndThickness)
{
	const Request r = ComputeProbeRequest(100, 0xFF);
	EXPECT_EQ(r.surfaces, SURF_All);
	EXPECT_EQ(r.maxDistance, 100);
	EXPECT_EQ(r.approach, 100);
	EXPECT_FALSE(r.alreadyInside);
	EXPECT_EQ(ComputeProbeRequest(0, SURF_Wall).maxDistance, TRACE_CAP);
	EXPECT_EQ(ComputeProbeRequest(-5, SURF_Wall).approach, TRACE_CAP);
	EXPECT_EQ(ComputeProbeRequest(5000, SURF_Wall).maxDistance, TRACE_CAP);
}

// [MGOOOOOO] A probe 4 units short of a 64-thick wall: 64 through it, a dead end with too short a distance, refused to floors only, nothing in an empty room.
TEST(ComputeProbeAnswer, ThicknessOrCode)
{
	const Flight f = ComputeProbeFlight(0, 0, 32, 8, 16, 0, 0);
	const std::vector<Cell> wall = { Room(0, 0, 128), Void(12), Room(76, 0, 128) };
	const auto answer = [&](const std::vector<Cell> &cells, const Request &r) { return ComputeProbeAnswer(f, ComputeBurrowPath(f, cells, ComputeTraceReach(f, r), r)); };
	EXPECT_NEAR(answer(wall, ComputeProbeRequest(128, SURF_All)), 64, kTol);
	EXPECT_EQ(answer(wall, ComputeProbeRequest(32, SURF_All)), PROBE_DeadEnd);
	EXPECT_EQ(answer(wall, ComputeProbeRequest(128, SURF_Floor)), PROBE_Refused);
	EXPECT_EQ(answer({ Room(0, 0, 128) }, ComputeProbeRequest(128, SURF_All)), PROBE_NothingSolid);
	// [MGOOOOOO] A wall further off than the distance is not reached.
	EXPECT_EQ(answer({ Room(0, 0, 128), Void(60), Room(70, 0, 128) }, ComputeProbeRequest(40, SURF_All)), PROBE_NothingSolid);
}

// [MGOOOOOO] Raw 16.16 rounds to nearest and is held to 32 bits rather than wrapping.
TEST(ComputeToRaw16, RoundsAndClamps)
{
	EXPECT_EQ(ComputeToRaw16(1.0), 65536);
	EXPECT_EQ(ComputeToRaw16(-2.5), -163840);
	EXPECT_EQ(ComputeToRaw16(1.0 / 131072 + 1e-9), 1);
	EXPECT_EQ(ComputeToRaw16(1e9), 2147483647);
	EXPECT_EQ(ComputeToRaw16(-1e9), (-2147483647 - 1));
}

// [MGOOOOOO] A gravity run through the wall survives the wire to within a 16.16 step, its faces and sides whole.
TEST(ComputeRunWire, RoundTrip)
{
	const Flight f = Missile(123.25, 32.5, 10, 4, 0.25);
	BurrowRun run = ComputeRunStart(f, ComputeBurrowPath(f, { Room(0, 0, 128), Void(1.2), Room(7.6, 0, 128) }, 30, Asks(SURF_Wall)), 20, 3);
	run.t = 7.25;
	run.flags = RUN_InBurrowState | RUN_ExitChecked;
	run.plan.exitSide = SIDE_Ceiling;
	const WireRun w = ComputeRunToWire(run);
	EXPECT_EQ(w.faces, SURF_Wall | (SURF_Wall << 4));
	EXPECT_EQ(w.sides, SIDE_Ceiling << 2);
	const BurrowRun back = ComputeRunFromWire(w, 8, 16);
	const double step = 1.0 / 65536;
	EXPECT_NEAR(back.flight.x, run.flight.x, step);
	EXPECT_NEAR(back.flight.y, run.flight.y, step);
	EXPECT_NEAR(back.flight.z, run.flight.z, step);
	EXPECT_NEAR(back.flight.vx, run.flight.vx, step);
	EXPECT_NEAR(back.flight.vy, run.flight.vy, step);
	EXPECT_NEAR(back.flight.vz, run.flight.vz, step);
	EXPECT_NEAR(back.flight.gravity, run.flight.gravity, step);
	EXPECT_EQ(back.flight.radius, 8);
	EXPECT_EQ(back.flight.height, 16);
	EXPECT_EQ(back.plan.outcome, OUT_Tunnel);
	EXPECT_EQ(back.plan.entrySurface, SURF_Wall);
	EXPECT_EQ(back.plan.exitSurface, SURF_Wall);
	EXPECT_EQ(back.plan.entrySide, SIDE_Wall);
	EXPECT_EQ(back.plan.exitSide, SIDE_Ceiling);
	EXPECT_NEAR(back.plan.uEntry, run.plan.uEntry, step);
	EXPECT_NEAR(back.plan.uIn, run.plan.uIn, step);
	EXPECT_NEAR(back.plan.uOutStart, run.plan.uOutStart, step);
	EXPECT_NEAR(back.plan.uOut, run.plan.uOut, step);
	EXPECT_NEAR(back.plan.uExit, run.plan.uExit, step);
	EXPECT_NEAR(back.timeline.tIn, 20, step);
	EXPECT_NEAR(back.timeline.tOutStart, run.timeline.tOutStart, step);
	EXPECT_NEAR(back.timeline.tOut, run.timeline.tOut, step);
	EXPECT_EQ(back.t, 7.25);
	EXPECT_EQ(back.flags, RUN_InBurrowState | RUN_ExitChecked);
}

// [MGOOOOOO] A run the server rounds through the wire is the run its clients rebuild, value for value, so both step the same path.
TEST(ComputeRunWire, RoundedRunIsStable)
{
	const Flight f = Missile(100.3, 40.7, 9.3, -1.1, 0.37);
	const BurrowRun run = ComputeRunStart(f, ComputeBurrowPath(f, { Room(0, 0, 128), Void(1.2), Room(7.6, 0, 128) }, 30, Asks(SURF_Wall)), 5, 0);
	const BurrowRun once = ComputeRunFromWire(ComputeRunToWire(run), 8, 16);
	const BurrowRun twice = ComputeRunFromWire(ComputeRunToWire(once), 8, 16);
	EXPECT_EQ(once.flight.x, twice.flight.x);
	EXPECT_EQ(once.flight.vz, twice.flight.vz);
	EXPECT_EQ(once.flight.gravity, twice.flight.gravity);
	EXPECT_EQ(once.plan.uOut, twice.plan.uOut);
	EXPECT_EQ(once.timeline.tOut, twice.timeline.tOut);
	EXPECT_EQ(ComputeRunTic(once).u, ComputeRunTic(twice).u);
}

} // namespace
