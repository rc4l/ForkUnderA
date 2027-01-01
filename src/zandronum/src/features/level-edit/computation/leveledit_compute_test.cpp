// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/leveledit_compute.h"
#include "features/level-patch/spareslots.h"

#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::leveledit;

namespace {

const double kPi = 3.14159265358979323846;

// [Doruk-Aksoy] A 256 wide room, sector 0, with a 64 wide pillar sector 1 in its middle and a polyobject line to the pillar's left.
MapModel Room()
{
	MapModel m;
	m.vertices = { { 0, 0 }, { 0, 256 }, { 256, 256 }, { 256, 0 }, { 96, 96 }, { 160, 96 }, { 160, 160 }, { 96, 160 }, { 32, 100 }, { 32, 140 } };
	m.lines = { { 0, 1, 0, -1, false }, { 1, 2, 0, -1, false }, { 2, 3, 0, -1, false }, { 3, 0, 0, -1, false },
		{ 4, 5, 0, 1, false }, { 5, 6, 0, 1, false }, { 6, 7, 0, 1, false }, { 7, 4, 0, 1, false }, { 8, 9, 0, 0, true } };
	m.sectorCount = 2;
	m.Loaded();
	return m;
}

std::vector<Placed> Shifted(const MapModel &m, int sector, double dx, double dy)
{
	std::vector<Placed> moves;
	for (int v : m.SectorVertices(sector))
		moves.push_back(Placed{ v, Point{ m.vertices[v].x + dx, m.vertices[v].y + dy } });
	return moves;
}

void ExpectPoint(const Point &at, double x, double y)
{
	EXPECT_NEAR(at.x, x, 1e-6);
	EXPECT_NEAR(at.y, y, 1e-6);
}

} // namespace

TEST(LevelEdit, MovesAndTurnsRoundAPoint)
{
	ExpectPoint(ComputeMoved(Point{ 10, 0 }, Motion{ 1, 2, 0, Point{ 0, 0 } }), 11, 2);
	ExpectPoint(ComputeMoved(Point{ 10, 5 }, Motion{ 0, 0, kPi / 2, Point{ 5, 5 } }), 5, 10);
}

TEST(LevelEdit, SnapsToFixedPoint)
{
	EXPECT_EQ(ComputeSnapped(1.0 / 65536 + 1e-9), 1.0 / 65536);
	EXPECT_EQ(ComputeSnapped(Point{ -0.5, 2 }).x, -0.5);
}

TEST(LevelEdit, LinesClashWhenTheyCrossTouchOrOverlap)
{
	const Segment a = { { 0, 0 }, { 10, 0 } };
	EXPECT_TRUE(ComputeLinesClash(a, { { 5, -5 }, { 5, 5 } }));
	EXPECT_TRUE(ComputeLinesClash(a, { { 5, 0 }, { 5, 5 } }));
	EXPECT_TRUE(ComputeLinesClash({ { 5, 0 }, { 5, 5 } }, a));
	EXPECT_TRUE(ComputeLinesClash(a, { { 5, 5 }, { 5, 0 } }));
	EXPECT_TRUE(ComputeLinesClash({ { 5, 5 }, { 5, 0 } }, a));
	EXPECT_TRUE(ComputeLinesClash(a, { { 10, 0 }, { 0, 0 } }));
	EXPECT_TRUE(ComputeLinesClash(a, a));
}

TEST(LevelEdit, LinesSharingAnEndClashOnlyWhenOneLiesOnTheOther)
{
	const Segment a = { { 0, 0 }, { 10, 0 } };
	EXPECT_FALSE(ComputeLinesClash(a, { { 10, 0 }, { 10, 10 } }));
	EXPECT_FALSE(ComputeLinesClash(a, { { 10, 10 }, { 10, 0 } }));
	EXPECT_FALSE(ComputeLinesClash(a, { { 0, 0 }, { 0, 10 } }));
	EXPECT_FALSE(ComputeLinesClash(a, { { 0, 10 }, { 0, 0 } }));
	EXPECT_TRUE(ComputeLinesClash(a, { { 0, 0 }, { 5, 0 } }));
	EXPECT_TRUE(ComputeLinesClash({ { 0, 0 }, { 5, 0 } }, a));
}

TEST(LevelEdit, LinesApartDoNotClash)
{
	const Segment a = { { 0, 0 }, { 10, 10 } };
	EXPECT_FALSE(ComputeLinesClash(a, { { 20, 0 }, { 30, 0 } }));
	EXPECT_FALSE(ComputeLinesClash({ { 20, 0 }, { 30, 0 } }, a));
	EXPECT_FALSE(ComputeLinesClash(a, { { 0, 20 }, { 10, 20 } }));
	EXPECT_FALSE(ComputeLinesClash({ { 0, 20 }, { 10, 20 } }, a));
	EXPECT_FALSE(ComputeLinesClash(a, { { 6, 0 }, { 10, 4 } }));
	EXPECT_FALSE(ComputeLinesClash(a, { { 9, 1 }, { 6, 2 } }));
	EXPECT_FALSE(ComputeLinesClash({ { 0, 0 }, { 3, 3 } }, { { 0, 9 }, { 9, 0 } }));
}

TEST(LevelEdit, PointsInAConvexOutline)
{
	const std::vector<Point> square = { { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } };
	EXPECT_TRUE(ComputeInConvex(Point{ 5, 5 }, square));
	EXPECT_TRUE(ComputeInConvex(Point{ 1, 1 }, square));
	EXPECT_FALSE(ComputeInConvex(Point{ 5, 0 }, square));
	EXPECT_FALSE(ComputeInConvex(Point{ 5, 12 }, square));
	EXPECT_FALSE(ComputeInConvex(Point{ 0, 0 }, {}));
}

TEST(LevelEdit, PointsALineSweptOver)
{
	const Segment was = { { 0, 0 }, { 0, 100 } }, now = { { 100, 0 }, { 100, 100 } };
	EXPECT_TRUE(ComputeSwept(Point{ 20, 60 }, was, now));
	EXPECT_TRUE(ComputeSwept(Point{ 60, 20 }, was, now));
	EXPECT_TRUE(ComputeSwept(Point{ 50, 50 }, was, now));
	EXPECT_TRUE(ComputeSwept(Point{ 20, 60 }, now, was));
	EXPECT_FALSE(ComputeSwept(Point{ 120, 60 }, was, now));
	const Segment turned = { { 0, 0 }, { 100, 100 } };
	EXPECT_TRUE(ComputeSwept(Point{ 20, 60 }, was, turned));
	EXPECT_FALSE(ComputeSwept(Point{ 50, 50 }, was, turned));
	EXPECT_FALSE(ComputeSwept(Point{ 0, 50 }, was, Segment{ { 100, 0 }, { 0, 100 } }));
}

TEST(LevelEdit, FindsLinesAndVerticesOfEachOther)
{
	const MapModel m = Room();
	EXPECT_EQ(m.VertexLine(0, 0), 0);
	EXPECT_EQ(m.VertexLine(0, 1), 3);
	EXPECT_EQ(m.VertexLine(0, 2), -1);
	EXPECT_EQ(m.VertexLine(0, -1), -1);
	EXPECT_EQ(m.VertexLine(8, 0), -1);
	EXPECT_TRUE(m.Movable(4));
	EXPECT_FALSE(m.Movable(8));
	EXPECT_EQ(m.SectorVertices(1), (std::vector<int>{ 4, 5, 6, 7 }));
	EXPECT_EQ(m.SectorVertices(0), (std::vector<int>{ 0, 1, 2, 3, 4, 5, 6, 7 }));
	EXPECT_TRUE(m.SectorVertices(5).empty());
}

TEST(LevelEdit, MovesASectorWhereItFits)
{
	MapModel m = Room();
	EXPECT_TRUE(m.Move(Shifted(m, 1, -60, 0)));
	ExpectPoint(m.vertices[4], 36, 96);
	EXPECT_FALSE(m.Move(Shifted(m, 1, -40, 0)));
	EXPECT_FALSE(m.Move(Shifted(m, 1, -36, 0)));
	ExpectPoint(m.vertices[4], 36, 96);
}

TEST(LevelEdit, RefusesAWallJumpedOverWhole)
{
	MapModel m = Room();
	EXPECT_FALSE(m.Fits(Shifted(m, 1, 400, 0)));
	// [Doruk-Aksoy] The room's left wall sweeps over the pillar and past it, its ends going round.
	EXPECT_FALSE(m.Fits({ Placed{ 0, Point{ 200, 0 } }, Placed{ 1, Point{ 200, 256 } } }));
	EXPECT_FALSE(m.Fits({ Placed{ 1, Point{ 200, 256 } }, Placed{ 0, Point{ 200, 0 } }, Placed{ 7, Point{ 90, 160 } } }));
	EXPECT_TRUE(m.Fits({ Placed{ 0, Point{ 64, 0 } }, Placed{ 1, Point{ 64, 256 } } }));
}

TEST(LevelEdit, RefusesALineTooShort)
{
	const MapModel m = Room();
	EXPECT_FALSE(m.Fits({ Placed{ 4, Point{ 159.5, 96 } } }));
	EXPECT_TRUE(m.Fits({ Placed{ 4, Point{ 150, 96 } } }));
}

TEST(LevelEdit, LetsLinesThatAlreadyTouchedMove)
{
	MapModel m = Room();
	m.vertices.push_back(Point{ 128, 96 });
	m.vertices.push_back(Point{ 128, 50 });
	m.lines.push_back(ModelLine{ 10, 11, 0, 0, false });
	EXPECT_TRUE(m.Fits({ Placed{ 11, Point{ 120, 50 } } }));
}

TEST(LevelEdit, SplitsALine)
{
	MapModel m = Room();
	EXPECT_EQ(m.Split(0, 0.25), 10);
	ExpectPoint(m.vertices[10], 0, 64);
	EXPECT_EQ(m.lines[0].v2, 10);
	ASSERT_EQ(m.lines.size(), 10u);
	EXPECT_EQ(m.lines[9].v1, 10);
	EXPECT_EQ(m.lines[9].v2, 1);
	EXPECT_EQ(m.lines[9].front, 0);
	ASSERT_EQ(m.changes.size(), 1u);
	EXPECT_EQ(m.changes[0].kind, int(Change::kSplit));
	EXPECT_EQ(m.changes[0].lines, (std::vector<int>{ 9 }));
	EXPECT_EQ(m.changes[0].vertices, (std::vector<int>{ 10 }));
	EXPECT_EQ(m.lines[9].like, 0);
	EXPECT_EQ(m.VertexLine(1, 0), 1);
	EXPECT_EQ(m.VertexLine(1, 1), 9);
	EXPECT_NEAR(m.changes[0].before, 64, 1e-9);
	EXPECT_NEAR(m.changes[0].after, 192, 1e-9);
	EXPECT_EQ(m.Split(8, 0.5), -1);
	EXPECT_EQ(m.Split(1, 0), -1);
	EXPECT_EQ(m.Split(1, 1), -1);
}

TEST(LevelEdit, JoinsASplitLineAgain)
{
	MapModel m = Room();
	const int first = m.Split(0, 0.25), second = m.Split(9, 0.5);
	EXPECT_EQ(m.lines[10].like, 0);
	EXPECT_FALSE(m.RemoveVertex(0));
	EXPECT_FALSE(m.RemoveVertex(4));
	EXPECT_FALSE(m.RemoveVertex(99));
	m.Settle();
	EXPECT_TRUE(m.changes.empty());
	// [Doruk-Aksoy] The vertex in the middle goes, and what the second split left stands on where the first began.
	ASSERT_TRUE(m.RemoveVertex(first));
	EXPECT_EQ(m.lines[0].v2, second);
	EXPECT_TRUE(m.lines[9].gone);
	EXPECT_FALSE(m.Live(9));
	EXPECT_FALSE(m.Movable(first));
	EXPECT_EQ(m.changes[0].kind, int(Change::kJoin));
	EXPECT_EQ(m.changes[0].line, 0);
	EXPECT_EQ(m.changes[0].lines, (std::vector<int>{ 9 }));
	EXPECT_EQ(m.changes[0].vertices, (std::vector<int>{ first }));
	EXPECT_EQ(m.LinesOfSector(0).size(), 9u);
	EXPECT_EQ(m.Split(9, 0.5), -1);
	// [Doruk-Aksoy] Its places are taken again only once the map let go of them.
	EXPECT_EQ(m.Split(1, 0.5), 12);
	m.Settle();
	EXPECT_EQ(m.Split(2, 0.5), first);
	EXPECT_EQ(m.lines[9].v1, first);
	EXPECT_FALSE(m.lines[9].gone);
	EXPECT_EQ(m.lines.size(), 12u);
}

TEST(LevelEdit, JoinsOnlyWhereTheStraightLineFits)
{
	MapModel m = Room();
	// [Doruk-Aksoy] The room's left wall bent round a corner of the pillar, which the straight one would cut.
	ASSERT_TRUE(m.Move({ Placed{ 0, Point{ 90, 0 } } }));
	const int v = m.Split(0, 0.5);
	ASSERT_TRUE(m.Move({ Placed{ v, Point{ 10, 128 } } }));
	ASSERT_TRUE(m.Move({ Placed{ 1, Point{ 130, 256 } } }));
	EXPECT_FALSE(m.RemoveVertex(v));
	ASSERT_TRUE(m.Move({ Placed{ 1, Point{ 60, 256 } } }));
	EXPECT_TRUE(m.RemoveVertex(v));
	// [Doruk-Aksoy] Nor is a line made shorter than one may be.
	MapModel n = Room();
	const int bend = n.Split(0, 0.5), end = n.Split(9, 0.5);
	ASSERT_TRUE(n.Move({ Placed{ bend, Point{ 40, 64 } }, Placed{ end, Point{ 0.5, 1 } } }));
	EXPECT_FALSE(n.RemoveVertex(bend));
}

TEST(LevelEdit, FindsTheSectorAtAPoint)
{
	const MapModel m = Room();
	int line = -2;
	EXPECT_EQ(m.SectorAt(Point{ 128, 128 }, &line), 1);
	EXPECT_EQ(line, 5);
	EXPECT_EQ(m.SectorAt(Point{ 200, 128 }), 0);
	EXPECT_EQ(m.SectorAt(Point{ 60, 128 }, &line), 0);
	EXPECT_EQ(line, 7);
	EXPECT_EQ(m.SectorAt(Point{ -10, 128 }), -1);
	EXPECT_EQ(m.SectorAt(Point{ 300, 128 }, &line), -1);
	EXPECT_EQ(line, -1);
}

TEST(LevelEdit, AddsASectorInsideAnother)
{
	MapModel m = Room();
	const std::vector<Point> corners = ComputePolygon(Point{ 210, 128 }, 20, 4, kPi / 4);
	EXPECT_EQ(m.AddSector(corners, 7), 2);
	EXPECT_EQ(m.sectorCount, 3);
	ASSERT_EQ(m.lines.size(), 13u);
	EXPECT_EQ(m.lines[12].v1, 13);
	EXPECT_EQ(m.lines[12].v2, 10);
	EXPECT_EQ(m.lines[12].front, 0);
	EXPECT_EQ(m.lines[12].back, 2);
	EXPECT_EQ(m.changes[0].line, 2);
	EXPECT_EQ(m.changes[0].tag, 7);
	EXPECT_EQ(m.changes[0].sector, 2);
	EXPECT_EQ(m.changes[0].vertices, (std::vector<int>{ 10, 11, 12, 13 }));
	EXPECT_EQ(m.added[0].like, 0);
	EXPECT_EQ(m.lines[12].like, -1);
	EXPECT_EQ(m.SectorAt(Point{ 210, 128 }), 2);
	EXPECT_EQ(m.SectorAt(Point{ 185, 128 }), 0);
	EXPECT_TRUE(m.Move(Shifted(m, 2, 10, 0)));
}

TEST(LevelEdit, RemovesASectorItAdded)
{
	MapModel m = Room();
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 210, 128 }, 30, 4, 0), 7), 2);
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 210, 128 }, 10, 3, 0), 8), 3);
	EXPECT_EQ(m.added[1].like, 0);
	EXPECT_EQ(m.lines[13].front, 2);
	m.Settle();
	EXPECT_FALSE(m.RemoveSector(1));
	EXPECT_FALSE(m.RemoveSector(2));
	EXPECT_FALSE(m.RemoveSector(9));
	EXPECT_FALSE(m.RemoveVertex(10));
	ASSERT_TRUE(m.RemoveSector(3));
	EXPECT_EQ(m.changes[0].kind, int(Change::kRemove));
	EXPECT_EQ(m.changes[0].sector, 3);
	EXPECT_EQ(m.changes[0].parent, 2);
	EXPECT_EQ(m.changes[0].lines, (std::vector<int>{ 13, 14, 15 }));
	EXPECT_EQ(m.changes[0].vertices, (std::vector<int>{ 14, 15, 16 }));
	EXPECT_EQ(m.SectorAt(Point{ 210, 128 }), 2);
	EXPECT_TRUE(m.SectorVertices(3).empty());
	EXPECT_FALSE(m.RemoveSector(3));
	ASSERT_TRUE(m.RemoveSector(2));
	EXPECT_EQ(m.SectorAt(Point{ 210, 128 }), 0);
	m.Settle();
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ 210, 128 }, 10, 3, 0), 9), 2);
	EXPECT_EQ(m.added[0].tag, 9);
	EXPECT_EQ(m.changes[0].lines, (std::vector<int>{ 9, 10, 11 }));
	EXPECT_EQ(m.changes[0].vertices, (std::vector<int>{ 10, 11, 12 }));
	EXPECT_EQ(m.sectorCount, 4);
	EXPECT_EQ(m.lines.size(), 16u);
}

TEST(LevelEdit, AddsASectorInTheVoid)
{
	MapModel m = Room();
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 210, 128 }, 30, 4, 0), 7), 2);
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 400, 128 }, 20, 4, 0), 8), 3);
	EXPECT_EQ(m.changes[1].parent, -1);
	EXPECT_EQ(m.changes[1].line, 2);
	EXPECT_EQ(m.added[1].like, 0);
	EXPECT_TRUE(m.added[1].outside);
	EXPECT_FALSE(m.added[0].outside);
	for (int line : m.changes[1].lines)
	{
		EXPECT_EQ(m.lines[line].front, 3);
		EXPECT_EQ(m.lines[line].back, -1);
	}
	EXPECT_EQ(m.SectorAt(Point{ 400, 128 }), 3);
	EXPECT_EQ(m.SectorAt(Point{ 300, 128 }), -1);
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 400, 128 }, 5, 3, 0), 9), 4);
	EXPECT_FALSE(m.RemoveSector(3));
	EXPECT_TRUE(m.RemoveSector(4));
	EXPECT_TRUE(m.Move(Shifted(m, 3, 10, 0)));
	m.Settle();
	EXPECT_TRUE(m.RemoveSector(3));
	EXPECT_EQ(m.changes[0].parent, -1);
	EXPECT_EQ(m.SectorAt(Point{ 400, 128 }), -1);
}

TEST(LevelEdit, AVoidSectorIsLikeTheAddedOneItIsNearest)
{
	MapModel m = Room();
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 400, 128 }, 20, 4, 0), 0), 2);
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 500, 128 }, 20, 4, 0), 0), 3);
	EXPECT_EQ(m.lines[m.changes[1].line].front, 2);
	EXPECT_EQ(m.added[1].like, 0);
}

TEST(LevelEdit, FindsTheNearestWallWanted)
{
	const MapModel m = Room();
	const Point at = { 20, 20 };
	EXPECT_EQ(m.NearestLine(at), 0);
	EXPECT_EQ(m.NearestLine(at, [](int line) { return line > 3; }), 4);
	EXPECT_EQ(m.NearestLine(at, [](int) { return false; }), -1);
}

TEST(LevelEdit, Shows3DFloors)
{
	MapModel m = Room();
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 400, 128 }, 20, 4, 0), 0), 2);
	EXPECT_FALSE(m.AddFloor(0, 9, 3, 255));
	EXPECT_FALSE(m.AddFloor(-1, 2, 3, 255));
	EXPECT_FALSE(m.AddFloor(2, 2, 3, 255));
	m.sectorCount++;
	m.added.push_back(ModelSector{ 0, 0, false });
	EXPECT_FALSE(m.AddFloor(0, 3, 3, 255));
	ASSERT_GE(m.Split(m.changes[0].lines[0], 0.5), 0);
	ASSERT_TRUE(m.AddFloor(1, 2, 3, 128));
	EXPECT_FALSE(m.AddFloor(1, 2, 3, 128));
	EXPECT_EQ(m.changes.back().kind, int(Change::kFloor));
	EXPECT_EQ(m.changes.back().floor.sector, 1);
	EXPECT_EQ(m.changes.back().floor.control, 2);
	EXPECT_EQ(m.changes.back().floor.flags, 3);
	EXPECT_EQ(m.changes.back().floor.alpha, 128);
	EXPECT_EQ(m.changes.back().floor.master, m.changes[0].lines[0]);
	EXPECT_FALSE(m.RemoveFloor(0, 2));
	EXPECT_TRUE(m.RemoveFloor(1, 2));
	EXPECT_EQ(m.changes.back().kind, int(Change::kDropFloor));
	EXPECT_TRUE(m.floors.empty());
	for (int line : m.LinesOfSector(2))
		m.lines[line].rest = true;
	ASSERT_TRUE(m.AddFloor(1, 2, 3, 128));
	EXPECT_EQ(m.floors[0].master, m.LinesOfSector(2)[0]);
}

TEST(LevelEdit, AnAddedSectorHasThe3DFloorsRoundIt)
{
	MapModel m = Room();
	m.floors = { ModelFloor{ 0, 1, 3, 255, 4, true }, ModelFloor{ 0, 1, 5, 255, 4, true, true }, ModelFloor{ 1, 0, 3, 255, 0, true } };
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 210, 128 }, 30, 4, 0), 7), 2);
	ASSERT_EQ(m.floors.size(), 4u);
	EXPECT_EQ(m.floors[3].sector, 2);
	EXPECT_EQ(m.floors[3].control, 1);
	EXPECT_EQ(m.floors[3].flags, 3);
	EXPECT_EQ(m.floors[3].master, 4);
	EXPECT_FALSE(m.floors[3].loaded);
	ASSERT_EQ(m.changes.size(), 2u);
	EXPECT_EQ(m.changes[1].kind, int(Change::kFloor));
	EXPECT_EQ(m.changes[1].floor.sector, 2);

	// [Doruk-Aksoy] The map's own is only marked, since the map brings it back.
	EXPECT_TRUE(m.RemoveFloor(0, 1));
	EXPECT_TRUE(m.floors[0].gone);
	EXPECT_FALSE(m.RemoveFloor(0, 1));

	m.Settle();
	ASSERT_EQ(m.AddSector(ComputePolygon(Point{ 400, 128 }, 20, 4, 0), 0), 3);
	ASSERT_TRUE(m.AddFloor(1, 3, 3, 255));
	ASSERT_TRUE(m.RemoveSector(2));
	ASSERT_TRUE(m.RemoveSector(3));
	EXPECT_EQ(m.floors.size(), 3u);
	ASSERT_EQ(m.changes.size(), 6u);
	EXPECT_EQ(m.changes[2].kind, int(Change::kDropFloor));
	EXPECT_EQ(m.changes[3].kind, int(Change::kRemove));
	EXPECT_EQ(m.changes[4].floor.control, 3);
}

TEST(LevelEdit, AddsNoMoreThanTheSpareSlotsTake)
{
	MapModel m = Room();
	EXPECT_EQ(m.LoadedVertices(), 10);
	EXPECT_EQ(m.LoadedLines(), 9);
	EXPECT_EQ(m.LoadedSectors(), 2);
	EXPECT_TRUE(m.HasRoom(kSpareLines, kSpareSectors));
	EXPECT_FALSE(m.HasRoom(kSpareLines + 1, 0));
	EXPECT_FALSE(m.HasRoom(0, kSpareSectors + 1));
	const int v = m.Split(0, 0.5);
	EXPECT_FALSE(m.HasRoom(kSpareLines, 0));
	ASSERT_TRUE(m.RemoveVertex(v));
	m.Settle();
	EXPECT_TRUE(m.HasRoom(kSpareLines, 0));
	for (int i = 0; i < kSpareSectors; i++)
		ASSERT_GE(m.AddSector(ComputePolygon(Point{ 6.0 + i % 16 * 5, 6.0 + i / 16 * 5 }, 2, 3, 0), 0), 0);
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ 210, 128 }, 10, 3, 0), 0), -1);
}

TEST(LevelEdit, RefusesASectorThatMeetsAWallOrHoldsOne)
{
	MapModel m = Room();
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ 170, 128 }, 20, 4, 0), 0), -1);
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ 128, 128 }, 80, 4, 0.7853981), 0), -1);
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ kFarthest, 128 }, 20, 4, 0), 0), -1);
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ 128, -kFarthest }, 20, 4, 0), 0), -1);
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ 128, 128 }, 900, 4, 0), 0), -1);
	MapModel bare;
	bare.vertices = { { 0, 0 } };
	EXPECT_EQ(bare.AddSector(ComputePolygon(Point{ 0, 0 }, 20, 4, 0), 0), -1);
	EXPECT_EQ(m.AddSector(ComputePolygon(Point{ 210, 128 }, 0.5, 4, 0), 0), -1);
	EXPECT_EQ(m.AddSector({ Point{ 200, 128 }, Point{ 210, 128 } }, 0), -1);
	EXPECT_EQ(m.sectorCount, 2);
}

TEST(LevelEdit, PolygonsRunCounterclockwise)
{
	const std::vector<Point> p = ComputePolygon(Point{ 10, 20 }, 5, 4, 0);
	ASSERT_EQ(p.size(), 4u);
	EXPECT_NEAR(p[0].x, 15, 1e-4);
	EXPECT_NEAR(p[1].y, 25, 1e-4);
}

TEST(LevelEdit, FlatsFollowTheirSector)
{
	const FlatPlace slid = ComputeFollowedFlat(FlatPlace{ 3, 4, 0 }, Motion{ 16, 8, 0, Point{ 0, 0 } });
	EXPECT_NEAR(slid.x, -13, 1e-9);
	EXPECT_NEAR(slid.y, 12, 1e-9);
	EXPECT_NEAR(slid.angle, 0, 1e-9);
	const FlatPlace turned = ComputeFollowedFlat(FlatPlace{ 0, 0, 0 }, Motion{ 0, 0, kPi / 2, Point{ 0, 0 } });
	EXPECT_NEAR(turned.x, 0, 1e-9);
	EXPECT_NEAR(turned.y, 0, 1e-9);
	EXPECT_NEAR(turned.angle, -kPi / 2, 1e-9);
}

TEST(LevelEdit, MotionsJoinAndUndo)
{
	const Motion turn = { 3, 0, kPi / 2, Point{ 5, 5 } }, slide = { 4, 8, 0, Point{ 0, 0 } };
	const Point at = { 7, -2 }, both = ComputeMoved(ComputeMoved(at, turn), slide);
	const Motion joined = ComputeJoined(turn, slide);
	ExpectPoint(ComputeMoved(at, joined), both.x, both.y);
	ExpectPoint(ComputeMoved(both, ComputeUndone(joined)), at.x, at.y);
	EXPECT_NEAR(ComputeJoined(joined, ComputeUndone(joined)).angle, 0, 1e-12);
}

TEST(LevelEdit, SlopesFollowTheirSector)
{
	const auto height = [](const Slope &s, const Point &at) { return -(s.a * at.x + s.b * at.y + s.d); };
	const Slope was = { 0.25, -0.5, 12 };
	const Motion m = { 40, -24, 1, Point{ 16, 64 } };
	const Slope now = ComputeFollowedSlope(was, m, Point{ 60, 60 });
	for (const Point &at : { Point{ 0, 0 }, Point{ 100, 30 }, Point{ -7, 200 } })
		EXPECT_NEAR(height(now, ComputeMoved(at, m)), height(was, at), 0.01);
	EXPECT_NEAR(std::hypot(now.a, now.b), std::hypot(was.a, was.b), 1e-4);
	// [Doruk-Aksoy] However often it turns, far from the map's origin.
	const Point pivot = { 9000, -7000 };
	Slope s = was;
	for (int i = 0; i < 3500; i++)
		s = ComputeFollowedSlope(s, Motion{ 0, 0, kPi / 175, pivot }, Point{ 9040, -7000 });
	EXPECT_NEAR(height(s, pivot), height(was, pivot), 0.5);
}

TEST(LevelEdit, FindsEverySectorInsideAnother)
{
	MapModel m = Room();
	EXPECT_EQ(m.SectorsWithin(0), (std::vector<int>{ 0, 1 }));
	EXPECT_EQ(m.SectorsWithin(1), std::vector<int>{ 1 });
	EXPECT_EQ(m.SectorsWithin(7), std::vector<int>{ 7 });
	const int nested = m.AddSector(ComputePolygon(Point{ 128, 128 }, 16, 4, 0), 0), deep = m.AddSector(ComputePolygon(Point{ 128, 128 }, 8, 4, 0), 0);
	EXPECT_EQ(m.SectorsWithin(0), (std::vector<int>{ 0, 1, nested, deep }));
	EXPECT_EQ(m.SectorsWithin(1), (std::vector<int>{ 1, nested, deep }));
}

TEST(LevelEdit, ASectorInTwoPlacesHoldsNothingBetweenThem)
{
	MapModel m = Room();
	const int second = m.AddSector(ComputePolygon(Point{ 220, 220 }, 12, 4, 0), 0);
	for (ModelLine &l : m.lines)
		l.back = l.back == second ? 1 : l.back;
	m.Refile();
	EXPECT_EQ(m.SectorsWithin(1), std::vector<int>{ 1 });
}

TEST(LevelEdit, WhatReachesPastAHoleIsNotInIt)
{
	MapModel m = Room();
	// [Doruk-Aksoy] The pillar's sector is behind the room's wall too, as in a map whose lines don't close.
	m.lines[0].back = 1;
	m.Refile();
	EXPECT_EQ(m.SectorsWithin(0), std::vector<int>{ 0 });
}

TEST(LevelEdit, FloorsFollowUnlessTheyCarryOnPastTheirSector)
{
	MapModel m = Room();
	const auto add = [&m](double x, double y) { return m.AddSector(ComputePolygon(Point{ x, y }, 12, 4, 0), 0); };
	const int slab = add(40, 200), slabToo = add(200, 40), control = add(700, 0), water = add(800, 0), own = add(900, 0);
	for (int s : { 0, 1, slab })
		ASSERT_TRUE(m.AddFloor(s, water, 0, 255));
	for (int s : { slab, slabToo })
		ASSERT_TRUE(m.AddFloor(s, control, 0, 255));
	ASSERT_TRUE(m.AddFloor(slab, own, 0, 255));
	const auto follow = [&m](const std::vector<int> &group) {
		std::vector<std::vector<int>> found;
		for (const FollowingFloor &f : m.FloorsFollowing(group))
			found.push_back({ f.sector, f.control, f.sole });
		return found;
	};
	EXPECT_EQ(follow({ slab }), (std::vector<std::vector<int>>{ { slab, control, 0 }, { slab, own, 1 } }));
	EXPECT_TRUE(follow({ 1 }).empty());
	EXPECT_EQ(follow({ 0, 1, slab }).size(), 5u);
	EXPECT_EQ(m.FloorBeside(slab, water), 0);
	EXPECT_EQ(m.FloorBeside(slab, control), -1);
	ASSERT_TRUE(m.RemoveFloor(slab, own));
	EXPECT_EQ(follow({ slab }).size(), 1u);
	// [Doruk-Aksoy] One the map came with is only marked gone.
	for (ModelFloor &f : m.floors)
		f.loaded = true;
	ASSERT_TRUE(m.RemoveFloor(slab, control));
	EXPECT_TRUE(follow({ slab }).empty());
	EXPECT_EQ(follow({ slabToo }), (std::vector<std::vector<int>>{ { slabToo, control, 1 } }));
}

TEST(LevelEdit, TheSectorsRoundAGroupAreThoseItIsNot)
{
	MapModel m = Room();
	const auto add = [&m](double x, double y, double radius) { return m.AddSector(ComputePolygon(Point{ x, y }, radius, 4, 0), 0); };
	const int slab = add(40, 200, 24), inner = add(40, 200, 8), alone = add(700, 0, 12);
	EXPECT_EQ(m.SectorsRound({ slab }), (std::vector<int>{ 0, inner }));
	EXPECT_EQ(m.SectorsRound({ slab, inner }), std::vector<int>{ 0 });
	EXPECT_EQ(m.SectorsRound({ inner }), std::vector<int>{ slab });
	EXPECT_TRUE(m.SectorsRound({ alone }).empty());
}

TEST(LevelEdit, AFlatGoesOnOnlyWithAllRoundItAlike)
{
	const FlatLook flat = { { 7, 0, 0, 65536, 0, 0, 0, 0, 65536, 65536 } };
	EXPECT_TRUE(ComputeGoesOn(flat, { flat }));
	EXPECT_TRUE(ComputeGoesOn(flat, { flat, flat }));
	EXPECT_FALSE(ComputeGoesOn(flat, {}));
	for (size_t i = 0; i < flat.size(); i++)
	{
		FlatLook other = flat;
		other[i] += 1;
		EXPECT_FALSE(ComputeGoesOn(flat, { flat, other })) << i;
	}
}

TEST(LevelEdit, AWholeMoveKeepsItsShapeAndStopsAtWalls)
{
	MapModel m = Room();
	const std::vector<int> group = { 1, m.AddSector(ComputePolygon(Point{ 128, 128 }, 16, 4, 0.2), 0) };
	const std::vector<Point> home = m.vertices;
	const auto middle = [&m](const std::vector<int> &corners) {
		Point at = { 0, 0 };
		for (int v : corners)
			at = Point{ at.x + m.vertices[v].x / double(corners.size()), at.y + m.vertices[v].y / double(corners.size()) };
		return at;
	};
	const std::vector<int> corners = m.MoveWhole(group, Motion{ 1, 0, 0, Point{ 0, 0 } });
	ASSERT_EQ(corners.size(), 8u);
	ASSERT_EQ(m.MoveWhole(group, Motion{ -1, 0, 0, Point{ 0, 0 } }), corners);
	// [Doruk-Aksoy] A whole turn in steps no corner lands on the grid of ends where it began.
	const Point centre = middle(corners);
	for (int i = 0; i < 360; i++)
		ASSERT_FALSE(m.MoveWhole(group, Motion{ 0, 0, 3.14159265358979323846 / 180, centre }).empty()) << i;
	for (int v : corners)
	{
		EXPECT_NEAR(m.vertices[v].x, home[v].x, 1.01 / 65536);
		EXPECT_NEAR(m.vertices[v].y, home[v].y, 1.01 / 65536);
	}
	const std::vector<Point> was = m.vertices;
	EXPECT_TRUE(m.MoveWhole(group, Motion{ 4000, 0, 0, Point{ 0, 0 } }).empty());
	EXPECT_TRUE(m.MoveWhole({}, Motion{ 1, 0, 0, Point{ 0, 0 } }).empty());
	for (int v : corners)
		EXPECT_EQ(m.vertices[v].x, was[v].x);
	// [Doruk-Aksoy] One that another call has moved since goes on from where that put it.
	const int one = corners[0];
	ASSERT_TRUE(m.Move({ Placed{ one, Point{ m.vertices[one].x + 1, m.vertices[one].y } } }));
	ASSERT_FALSE(m.MoveWhole(group, Motion{ 2, 0, 0, Point{ 0, 0 } }).empty());
	EXPECT_NEAR(m.vertices[one].x, home[one].x + 3, 1.01 / 65536);
}

TEST(LevelEdit, NamesTheVerticesChangesMade)
{
	MapModel m = Room();
	const int control = m.AddSector(ComputePolygon(Point{ -512, 0 }, 32, 4, 0), 0);
	ASSERT_TRUE(m.AddFloor(0, control, 1, 255));
	const size_t from = m.changes.size();
	// [Doruk-Aksoy] The 3D floor of the sector round it comes after the sector itself.
	const int sector = m.AddSector(ComputePolygon(Point{ 210, 50 }, 16, 4, 0), 0);
	ASSERT_EQ(m.changes.back().kind, int(Change::kFloor));
	EXPECT_EQ(ComputeMadeVertices(m.changes, from).size(), 4u);
	EXPECT_EQ(ComputeMadeVertices(m.changes, 0).size(), 8u);
	const size_t gone = m.changes.size();
	ASSERT_TRUE(m.RemoveSector(sector));
	EXPECT_TRUE(ComputeMadeVertices(m.changes, gone).empty());
}

TEST(LevelEdit, IndexesOnlyWhatIsThere)
{
	EXPECT_TRUE(ComputeIndexes(0, 1));
	EXPECT_FALSE(ComputeIndexes(-1, 1));
	EXPECT_FALSE(ComputeIndexes(1, 1));
}

TEST(LevelEdit, ASavedModelNamesOnlyWhatItHas)
{
	MapModel sound = Room();
	const int inside = sound.AddSector(ComputePolygon(Point{ 40, 40 }, 16, 4, 0), 5), outside = sound.AddSector(ComputePolygon(Point{ 512, 128 }, 32, 4, 0), 6);
	ASSERT_EQ(inside, 2);
	ASSERT_EQ(outside, 3);
	ASSERT_GE(sound.Split(0, 0.5), 0);
	ASSERT_GE(sound.Split(9, 0.5), 0);
	ASSERT_TRUE(sound.AddFloor(0, inside, 0, 255));
	EXPECT_TRUE(ComputeSavedSound(sound));
	const int added = sound.LoadedLines(), vertices = int(sound.vertices.size()), lines = int(sound.lines.size()), copied = lines - 2;
	ASSERT_EQ(sound.lines[copied].like, 0);

	const auto refuses = [&sound](const std::function<void(MapModel &)> &damage) {
		MapModel m = sound;
		damage(m);
		return !ComputeSavedSound(m);
	};
	for (int bad : { -1, 2, 1 << 30 })
		EXPECT_TRUE(refuses([bad](MapModel &m) { m.added[0].like = bad; })) << bad;
	for (int bad : { -2, vertices, -1 })
	{
		EXPECT_TRUE(refuses([=](MapModel &m) { m.lines[added].v1 = bad; })) << bad;
		EXPECT_TRUE(refuses([=](MapModel &m) { m.lines[0].v2 = bad; })) << bad;
	}
	for (int bad : { -2, sound.sectorCount })
	{
		EXPECT_TRUE(refuses([=](MapModel &m) { m.lines[copied].front = bad; })) << bad;
		EXPECT_TRUE(refuses([=](MapModel &m) { m.lines[copied].back = bad; })) << bad;
	}
	for (int bad : { -2, added })
		EXPECT_TRUE(refuses([=](MapModel &m) { m.lines[copied].like = bad; })) << bad;
	EXPECT_TRUE(refuses([=](MapModel &m) { m.lines[added].front = -1; }));
	for (int bad : { -1, sound.sectorCount })
	{
		EXPECT_TRUE(refuses([=](MapModel &m) { m.floors[0].sector = bad; })) << bad;
		EXPECT_TRUE(refuses([=](MapModel &m) { m.floors[0].control = bad; })) << bad;
	}
	for (int bad : { -1, lines })
		EXPECT_TRUE(refuses([=](MapModel &m) { m.floors[0].master = bad; })) << bad;
	EXPECT_FALSE(refuses([](MapModel &m) { m.floors[0].master = -1; m.floors[0].loaded = true; }));
	const auto dug = [&sound](int pit, int ground) {
		MapModel m = sound;
		m.pits[pit].ground = ground;
		return ComputeSavedSound(m);
	};
	EXPECT_TRUE(dug(inside, 0));
	EXPECT_FALSE(dug(1, 0));
	EXPECT_FALSE(dug(sound.sectorCount, 0));
	EXPECT_FALSE(dug(inside, -1));
	EXPECT_FALSE(dug(inside, sound.sectorCount));
}

TEST(LevelEdit, PushSpotsStartAlongThePush)
{
	const std::vector<Point> spots = ComputePushSpots(Point{ 0, 0 }, Point{ 8, 0 }, 16);
	ExpectPoint(spots[0], 8, 0);
	ExpectPoint(spots[1], 12, 0);
	EXPECT_NEAR(std::hypot(spots.back().x, spots.back().y), 40, 1e-9);
	ExpectPoint(ComputePushSpots(Point{ 0, 0 }, Point{ 0, 0 }, 16)[0], 4, 0);
}

TEST(LevelEdit, NudgesGoEverFurtherAllRound)
{
	const std::vector<Point> spots = ComputeNudges(Point{ 10, 20 });
	ASSERT_EQ(spots.size(), 56u);
	ExpectPoint(spots.front(), 10.125, 20);
	ExpectPoint(spots[2], 10, 20.125);
	ExpectPoint(spots[52], 2, 20);
}

TEST(LevelEdit, FindsCallsInCompiledScripts)
{
	const int call = 351;
	const auto any = [call](const std::vector<unsigned char> &code) { return ComputeCallsAny(code.data(), code.size(), call, kMoveVertex, kRemoveSector); };
	const unsigned char low = kSplitLine & 255, high = kSplitLine >> 8;
	EXPECT_TRUE(any({ 1, 240, 351 - 240, 2, low, high, 0 }));
	EXPECT_TRUE(any({ 7, 95, 1, 0, 0, 2, 0, 0, 0, low, high, 0, 0 }));
	EXPECT_FALSE(any({ 1, 240, 351 - 240, 2, 1, 0, 0 }));
	EXPECT_FALSE(any({ 95, 1, 0, 0, 2, 0, 0, 0, low, high, 0 }));
	EXPECT_FALSE(any({ 95, 1, 0, 0, 2, 0, 0, 0, low, high, 1, 0 }));
	EXPECT_FALSE(any({}));
}

TEST(LevelEdit, OwnVerticesTakeTheFirstThatMergedIntoEach)
{
	const int table[] = { 0, 2, 2, -1 };
	EXPECT_EQ(ComputeOwnVertices(table, 4, 4), (std::vector<int>{ 0, -1, 1, -1 }));
}
