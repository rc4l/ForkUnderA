// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-geometry/computation/geometry_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

using namespace zx::levelgeometry;

namespace {

Segment Line(double ax, double ay, double bx, double by)
{
	return Segment{ Point{ ax, ay }, Point{ bx, by } };
}

// [Doruk-Aksoy] A map line and which of its sides have a sector.
struct MapLine
{
	Segment line;
	bool front, back;
};

// [Doruk-Aksoy] A closed room walked clockwise, so its one-sided walls face inward.
std::vector<MapLine> Loop(const std::vector<Point> &corners, bool front, bool back)
{
	std::vector<MapLine> lines;
	for (size_t i = 0; i < corners.size(); i++)
		lines.push_back(MapLine{ Segment{ corners[i], corners[(i + 1) % corners.size()] }, front, back });
	return lines;
}

bool Inside(const std::vector<MapLine> &lines, double x, double y)
{
	EastRay ray(Point{ x, y });
	for (const MapLine &l : lines)
		ray.Add(l.line, l.front, l.back);
	return ray.Inside();
}

// [Doruk-Aksoy] A 256-unit room with a diamond pillar of void in its middle, its corners level with points tested.
std::vector<MapLine> RoomWithPillar()
{
	std::vector<MapLine> lines = Loop({ { 0, 0 }, { 0, 256 }, { 256, 256 }, { 256, 0 } }, true, false);
	const std::vector<MapLine> pillar = Loop({ { 128, 96 }, { 160, 128 }, { 128, 160 }, { 96, 128 } }, true, false);
	lines.insert(lines.end(), pillar.begin(), pillar.end());
	return lines;
}

std::vector<Edge> Edges(const std::vector<int> &ids, const std::vector<Point> &points)
{
	std::vector<Edge> edges;
	for (size_t i = 0; i < ids.size(); i++)
	{
		const size_t next = (i + 1) % ids.size();
		edges.push_back(Edge{ ids[i], ids[next], Segment{ points[i], points[next] }, -1 });
	}
	return edges;
}

} // namespace

TEST(LevelGeometry, TheNumbersNeverMove)
{
	EXPECT_EQ(kActorSector, 24170);
	EXPECT_EQ(kNearestLine, 24178);
	EXPECT_EQ(kSectorInPlay, 24181);
	EXPECT_EQ(kLineWithId, 24184);
	EXPECT_EQ(kFindSpot, 24186);
	EXPECT_EQ(kFoundLine, 24192);
	EXPECT_EQ(kPointInPolyobj, 5);
	EXPECT_EQ(kWallAny, 2);
	EXPECT_EQ(kNearSide, 3);
	EXPECT_EQ(kCountVertices, 2);
}

TEST(LevelGeometry, APointIsInsideWhenTheNearestLineEastFacesItWithASector)
{
	const std::vector<MapLine> map = RoomWithPillar();
	EXPECT_TRUE(Inside(map, 32, 40));
	EXPECT_TRUE(Inside(map, 200, 128));
	EXPECT_TRUE(Inside(map, 90, 128));     // level with the pillar's corners
	EXPECT_FALSE(Inside(map, 128, 128));   // in the pillar
	EXPECT_FALSE(Inside(map, 100, 128));
	EXPECT_FALSE(Inside(map, -8, 128));    // west of the room, whose west wall shows its back
	EXPECT_FALSE(Inside(map, 300, 128));   // no line further east
	EXPECT_FALSE(Inside(map, 128, 300));
}

TEST(LevelGeometry, APointOnAWallIsInside)
{
	const std::vector<MapLine> map = RoomWithPillar();
	EXPECT_TRUE(Inside(map, 0, 128));
	EXPECT_TRUE(Inside(map, 128, 256));
	EXPECT_TRUE(Inside(map, 256, 0));
	EXPECT_TRUE(Inside(map, 112, 112));
	EXPECT_FALSE(Inside({ MapLine{ Line(0, 0, 0, 64), false, false } }, 0, 32));
}

TEST(LevelGeometry, OfTwoLinesFromOneCornerTheWesternLeaningOneIsMetFirst)
{
	// [Doruk-Aksoy] A wedge of void opening upward from (64, 0) between two rooms' walls, met at its corner in either order.
	const MapLine left = { Line(64, 0, 32, 64), false, true }, right = { Line(96, 64, 64, 0), false, true };
	EXPECT_TRUE(Inside({ left, right }, 0, 0));
	EXPECT_TRUE(Inside({ right, left }, 0, 0));
	EXPECT_FALSE(Inside({ MapLine{ left.line, true, false }, right }, 0, 0));
}

TEST(LevelGeometry, CoincidentLinesAreOpenWhenEitherIs)
{
	const Segment north = Line(64, 0, 64, 64);
	EXPECT_TRUE(Inside({ { north, true, false }, { north, false, true } }, 0, 32));
	EXPECT_TRUE(Inside({ { north, false, true }, { north, true, false } }, 0, 32));
	EXPECT_FALSE(Inside({ { north, true, false }, { north, true, false } }, 0, 32));
}

TEST(LevelGeometry, ARayIsDecidedOnceItsCrossingIsPassed)
{
	EastRay ray(Point{ 0, 32 });
	EXPECT_FALSE(ray.DecidedBefore(1000));
	ray.Add(Line(64, 64, 64, 0), true, false);
	EXPECT_FALSE(ray.DecidedBefore(64));
	EXPECT_TRUE(ray.DecidedBefore(65));
	EastRay on(Point{ 64, 32 });
	on.Add(Line(64, 64, 64, 0), true, false);
	EXPECT_TRUE(on.DecidedBefore(0));
}

TEST(LevelGeometry, InsideLoopsByParity)
{
	const std::vector<Segment> box = { Line(0, 0, 0, 64), Line(0, 64, 64, 64), Line(64, 64, 64, 0), Line(64, 0, 0, 0) };
	EXPECT_TRUE(ComputeInsideLoops(box, Point{ 32, 32 }));
	EXPECT_FALSE(ComputeInsideLoops(box, Point{ -1, 32 }));
	EXPECT_FALSE(ComputeInsideLoops(box, Point{ 65, 32 }));
	EXPECT_FALSE(ComputeInsideLoops(box, Point{ 32, 65 }));
}

TEST(LevelGeometry, NearestPointOfALine)
{
	const Segment l = Line(0, 0, 100, 0);
	Nearest n = ComputeNearestOnLine(l, Point{ 30, 40 });
	EXPECT_EQ(n.at.x, 30);
	EXPECT_EQ(n.at.y, 0);
	EXPECT_EQ(n.distance, 40);
	EXPECT_EQ(ComputeNearestOnLine(l, Point{ -3, 4 }).distance, 5);
	EXPECT_EQ(ComputeNearestOnLine(l, Point{ 103, -4 }).distance, 5);
	EXPECT_EQ(ComputeNearestOnLine(Line(5, 5, 5, 5), Point{ 8, 9 }).distance, 5);
}

TEST(LevelGeometry, SidesOfALine)
{
	const Segment north = Line(0, 0, 0, 64);
	EXPECT_EQ(ComputeLineSide(north, Point{ 8, 0 }), 0);
	EXPECT_EQ(ComputeLineSide(north, Point{ 0, 8 }), 0);
	EXPECT_EQ(ComputeLineSide(north, Point{ -8, 0 }), 1);
}

TEST(LevelGeometry, WhatCountsAsAWall)
{
	const WallFacts oneSided = {}, open = { true, false, true, 128, 0, 0, 56 };
	EXPECT_TRUE(ComputeIsWall(kWallBlocking, oneSided));
	EXPECT_TRUE(ComputeIsWall(kWallOneSided, oneSided));
	EXPECT_FALSE(ComputeIsWall(kWallBlocking, open));
	EXPECT_FALSE(ComputeIsWall(kWallOneSided, open));
	EXPECT_TRUE(ComputeIsWall(kWallAny, open));

	WallFacts f = open;
	f.blocks = true;
	EXPECT_TRUE(ComputeIsWall(kWallBlocking, f));
	EXPECT_FALSE(ComputeIsWall(kWallOneSided, f));
	f = open;
	f.openBottom = 1;
	EXPECT_TRUE(ComputeIsWall(kWallBlocking, f));
	f.checkOpening = false;
	EXPECT_FALSE(ComputeIsWall(kWallBlocking, f));
	f = open;
	f.openTop = 55;
	EXPECT_TRUE(ComputeIsWall(kWallBlocking, f));
}

TEST(LevelGeometry, SearchesWidenUpToTheLongest)
{
	EXPECT_EQ(ComputeNextRadius(64, 1000), 256);
	EXPECT_EQ(ComputeNextRadius(256, 1000), 1000);
}

TEST(LevelGeometry, WhereAPointIs)
{
	const std::vector<Span> solids = { { 64, 80 } };
	EXPECT_EQ(ComputePointLocation(false, false, 32, 0, 128, solids), kPointVoid);
	EXPECT_EQ(ComputePointLocation(true, false, -1, 0, 128, solids), kPointBelowFloor);
	EXPECT_EQ(ComputePointLocation(true, false, 129, 0, 128, solids), kPointAboveCeiling);
	EXPECT_EQ(ComputePointLocation(true, true, 32, 0, 128, solids), kPointInPolyobj);
	EXPECT_EQ(ComputePointLocation(true, false, 64, 0, 128, solids), kPointIn3DFloor);
	EXPECT_EQ(ComputePointLocation(true, false, 80, 0, 128, solids), kPointOpen);
	EXPECT_EQ(ComputePointLocation(true, false, 0, 0, 128, solids), kPointOpen);
	EXPECT_EQ(ComputePointLocation(true, false, 128, 0, 128, solids), kPointOpen);
}

TEST(LevelGeometry, AShapeWalksEachLoopAndTakesHolesOffItsArea)
{
	// [Doruk-Aksoy] A room walked clockwise and a pillar counterclockwise, the room's lines out of order.
	std::vector<Edge> edges = Edges({ 10, 11, 12, 13 }, { { 0, 0 }, { 0, 256 }, { 256, 256 }, { 256, 0 } });
	std::swap(edges[1], edges[3]);
	const std::vector<Edge> hole = Edges({ 20, 21, 22, 23 }, { { 64, 64 }, { 128, 64 }, { 128, 128 }, { 64, 128 } });
	edges.insert(edges.end(), hole.begin(), hole.end());
	const Shape s = ComputeShape(3, edges);
	EXPECT_EQ(s.vertices, (std::vector<int>{ 10, 11, 12, 13, 20, 21, 22, 23 }));
	EXPECT_EQ(s.area, 256 * 256 - 64 * 64);
	EXPECT_EQ(s.minX, 0);
	EXPECT_EQ(s.minY, 0);
	EXPECT_EQ(s.maxX, 256);
	EXPECT_EQ(s.maxY, 256);
}

TEST(LevelGeometry, AShapeKeepsLooseEndsAndSharedCornersOnce)
{
	// [Doruk-Aksoy] Two triangles meeting at vertex 1, whose way on is the lower-numbered line, and a line inside with the sector on both sides.
	std::vector<Edge> edges = Edges({ 1, 2, 3 }, { { 0, 0 }, { 0, 8 }, { 8, 8 } });
	const std::vector<Edge> other = Edges({ 1, 4, 5 }, { { 0, 0 }, { 0, -8 }, { -8, -8 } });
	edges.insert(edges.end(), other.begin(), other.end());
	const double area = ComputeShape(3, edges).area;
	edges.push_back(Edge{ 6, 7, Line(-100, 1, 3, 2), 3 });
	const Shape s = ComputeShape(3, edges);
	EXPECT_EQ(s.vertices, (std::vector<int>{ 1, 2, 3, 4, 5, 6, 7 }));
	EXPECT_EQ(s.area, area);
	EXPECT_EQ(s.minX, -100);
	EXPECT_TRUE(ComputeShape(3, {}).vertices.empty());
}

TEST(LevelGeometry, NeighboursOnceEachAndNeverItself)
{
	std::vector<Edge> edges = Edges({ 1, 2, 3, 4, 5 }, { { 0, 0 }, { 0, 8 }, { 8, 8 }, { 9, 4 }, { 8, 0 } });
	edges[0].other = 7;
	edges[1].other = 0;
	edges[2].other = 7;
	edges[3].other = 3;
	EXPECT_EQ(ComputeShape(3, edges).neighbours, (std::vector<int>{ 7, 0 }));
}

TEST(LevelGeometry, ALineCrossesABoxOnlyThroughItsInside)
{
	const Point middle = { 0, 0 };
	EXPECT_TRUE(ComputeCrossesBox(Line(0, -100, 0, 100), middle, 16));
	EXPECT_TRUE(ComputeCrossesBox(Line(-4, 0, 4, 0), middle, 16));
	EXPECT_TRUE(ComputeCrossesBox(Line(-100, 90, 100, -90), middle, 16));
	EXPECT_FALSE(ComputeCrossesBox(Line(16, -100, 16, 100), middle, 16));
	EXPECT_FALSE(ComputeCrossesBox(Line(-16, -100, -16, 100), middle, 16));
	EXPECT_FALSE(ComputeCrossesBox(Line(-100, 16, 100, 16), middle, 16));
	EXPECT_FALSE(ComputeCrossesBox(Line(-100, -16, 100, -16), middle, 16));
	EXPECT_FALSE(ComputeCrossesBox(Line(0, 32, 32, 0), middle, 16));   // through a corner alone
	EXPECT_FALSE(ComputeCrossesBox(Line(0, 40, 40, 0), middle, 16));   // past the corner, its bounds over the box
	EXPECT_FALSE(ComputeCrossesBox(Line(40, 0, 0, 40), middle, 16));
}

TEST(LevelGeometry, RoomBetweenPlanesAnd3DFloors)
{
	const std::vector<Span> solids = { { 64, 80 } };
	EXPECT_TRUE(ComputeRoomFits(0, 64, 0, 200, solids));
	EXPECT_FALSE(ComputeRoomFits(0, 65, 0, 200, solids));
	EXPECT_TRUE(ComputeRoomFits(80, 120, 0, 200, solids));
	EXPECT_FALSE(ComputeRoomFits(79, 20, 0, 200, solids));
	EXPECT_FALSE(ComputeRoomFits(80, 121, 0, 200, solids));
	EXPECT_FALSE(ComputeRoomFits(-1, 10, 0, 200, solids));
}

TEST(LevelGeometry, FoundLinesNearestFirst)
{
	std::vector<Found> found = { { 4, 10 }, { 9, 2 }, { 3, 10 }, { 1, 30 } };
	ComputeSortFound(found);
	EXPECT_EQ(found[0].line, 9);
	EXPECT_EQ(found[1].line, 3);
	EXPECT_EQ(found[2].line, 4);
	EXPECT_EQ(found[3].line, 1);
}

TEST(LevelGeometry, APickedPointIsWithinTheBounds)
{
	const Shape s = ComputeShape(3, Edges({ 1, 2, 3 }, { { -8, 4 }, { 0, 20 }, { 8, 4 } }));
	const Point p = ComputePickedPoint(s, 0.25, 0.5);
	EXPECT_EQ(p.x, -4);
	EXPECT_EQ(p.y, 12);
}

TEST(LevelGeometry, NumbersForAcs)
{
	EXPECT_EQ(ComputeUnitsToAcs(1.5), 98304);
	EXPECT_EQ(ComputeUnitsToAcs(-0.5), -32768);
	EXPECT_EQ(ComputeUnitsToAcs(40000), INT32_MAX);
	EXPECT_EQ(ComputeUnitsToAcs(-40000), INT32_MIN);
	EXPECT_EQ(ComputeWholeToAcs(61440), 61440);
	EXPECT_EQ(ComputeWholeToAcs(1e12), INT32_MAX);
	EXPECT_EQ(ComputeHeading(Line(0, 0, 5, 0)), 0);
	EXPECT_EQ(ComputeHeading(Line(0, 0, 0, 5)), 0x4000);
	EXPECT_EQ(ComputeHeading(Line(0, 0, -5, 0)), 0x8000);
	EXPECT_EQ(ComputeHeading(Line(0, 0, 0, -5)), 0xC000);
	EXPECT_EQ(ComputeHeading(Line(0, 0, 100000, -0.001)), 0);
}
