// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/digplan_compute.h"
#include "features/level-patch/spareslots.h"

#include <cmath>
#include <cstddef>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::leveledit;

namespace {

// [Doruk-Aksoy] A 1024 wide room, sector 0, with a 64 wide pillar, sector 1, at 800, 800.
MapModel Hall()
{
	MapModel m;
	m.vertices = { { 0, 0 }, { 0, 1024 }, { 1024, 1024 }, { 1024, 0 }, { 768, 768 }, { 832, 768 }, { 832, 832 }, { 768, 832 } };
	m.lines = { { 0, 1, 0, -1, false }, { 1, 2, 0, -1, false }, { 2, 3, 0, -1, false }, { 3, 0, 0, -1, false },
		{ 4, 5, 0, 1, false }, { 5, 6, 0, 1, false }, { 6, 7, 0, 1, false }, { 7, 4, 0, 1, false } };
	m.sectorCount = 2;
	m.Loaded();
	return m;
}

Blast At(double x, double y, int flags = 0, double radius = 64, int tag = 7)
{
	return Blast{ Point{ x, y }, radius, 8, 0.1, tag, flags };
}

double AreaOf(const MapModel &m, int sector)
{
	double twice = 0;
	for (int l : m.LinesOfSector(sector))
	{
		const Segment s = m.SegmentOf(l);
		const double at = s.a.x * s.b.y - s.a.y * s.b.x;
		twice += (m.lines[l].back == sector ? at : 0) - (m.lines[l].front == sector ? at : 0);
	}
	return twice / 2;
}

// [Doruk-Aksoy] Every line has on each side the sector that is there, none meets another, and each pit's area is what it says.
void ExpectSound(const MapModel &m)
{
	std::vector<int> live;
	for (size_t i = 0; i < m.lines.size(); i++)
	{
		if (m.Live(int(i)))
			live.push_back(int(i));
	}
	for (int l : live)
	{
		const Segment s = m.SegmentOf(l);
		const double length = std::hypot(s.b.x - s.a.x, s.b.y - s.a.y), by = 1.0 / 64 / length;
		ASSERT_GE(length, kShortestLine);
		const Point middle = { (s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2 };
		ASSERT_EQ(m.lines[l].back, m.SectorAt(Point{ middle.x - (s.b.y - s.a.y) * by, middle.y + (s.b.x - s.a.x) * by })) << "line " << l;
		ASSERT_EQ(m.lines[l].front, m.SectorAt(Point{ middle.x + (s.b.y - s.a.y) * by, middle.y - (s.b.x - s.a.x) * by })) << "line " << l;
		for (int o : m.LinesNear(ComputeBoxOf(s)))
		{
			ASSERT_TRUE(o <= l || !ComputeLinesClash(s, m.SegmentOf(o))) << l << " meets " << o;
		}
	}
	for (const std::pair<const int, Pit> &p : m.pits)
	{
		ASSERT_FALSE(m.added[p.first - m.LoadedSectors()].gone);
		ASSERT_NEAR(AreaOf(m, p.first), p.second.digs.area, 0.5) << "pit " << p.first;
	}
}

double DepthOf(const MapModel &m, int sector)
{
	double depth = -1;
	for (const Change &c : m.changes)
	{
		for (const Change::Depth &d : c.depths)
			depth = d.sector == sector ? d.depth : depth;
	}
	return depth;
}

// [Doruk-Aksoy] What a full octagon of 64 covers.
const double kOctagon = 2 * std::sqrt(2.0) * 64 * 64;

} // namespace

TEST(DigPlan, KnowsItsFlags)
{
	EXPECT_TRUE(ComputeDigFlagsKnown(kDigPieces | kDigOldest | kDigClip));
	EXPECT_FALSE(ComputeDigFlagsKnown(3));
	EXPECT_FALSE(ComputeDigFlagsKnown(7 << 2));
	EXPECT_FALSE(ComputeDigFlagsKnown(1 << 11));
	EXPECT_FALSE(ComputeDigFlagsKnown(-1));
}

TEST(DigPlan, LoopsCloseEachItsOwnWay)
{
	// [Doruk-Aksoy] Two squares that share a corner, and an edge that leads nowhere.
	const std::vector<Segment> edges = { { { 0, 0 }, { 1, 0 } }, { { 1, 0 }, { 1, 1 } }, { { 1, 1 }, { 0, 1 } }, { { 0, 1 }, { 0, 0 } },
		{ { 1, 1 }, { 2, 1 } }, { { 2, 1 }, { 2, 2 } }, { { 2, 2 }, { 1, 2 } }, { { 1, 2 }, { 1, 1 } }, { { 5, 5 }, { 6, 5 } } };
	const std::vector<std::vector<int>> loops = ComputeLoops(edges);
	ASSERT_EQ(loops.size(), 2u);
	EXPECT_EQ(loops[0], (std::vector<int>{ 0, 1, 2, 3 }));
	EXPECT_EQ(loops[1], (std::vector<int>{ 4, 5, 6, 7 }));
}

TEST(DigPlan, AFirstBlastIsAPitOfItsOwn)
{
	MapModel m = Hall();
	const int pit = m.Dig(At(300, 300), 32, 0);
	ASSERT_EQ(pit, 2);
	ExpectSound(m);
	EXPECT_EQ(m.SectorAt(Point{ 300, 300 }), pit);
	EXPECT_NEAR(AreaOf(m, pit), kOctagon, 1);
	EXPECT_EQ(DepthOf(m, pit), 32);
	EXPECT_EQ(m.added[0].tag, 7);
	EXPECT_EQ(m.changes.back().kind, int(Change::kDig));
	EXPECT_EQ(m.changes.back().line, 2);
	EXPECT_EQ(m.changes.back().vertices.size(), 8u);
}

TEST(DigPlan, NothingIsDugWhereSomethingIsInTheWay)
{
	MapModel m = Hall();
	EXPECT_EQ(m.Dig(At(20, 300), 32, 0), -1);
	EXPECT_EQ(m.Dig(At(740, 800), 32, 0), -1);
	EXPECT_EQ(m.Dig(At(-500, 300), 32, 0), -1);
	EXPECT_EQ(m.Dig(At(800, 800, 0, 100), 32, 0), -1);
	const int other = m.AddSector(ComputePolygon(Point{ 300, 300 }, 40, 6, 0), 9);
	EXPECT_EQ(m.Dig(At(340, 300), 32, 0), -1);
	ExpectSound(m);
	EXPECT_EQ(m.LinesOfSector(other).size(), 6u);
}

TEST(DigPlan, TwoBlastsMergeIntoOnePit)
{
	MapModel m = Hall();
	const int pit = m.Dig(At(300, 300), 32, 0);
	EXPECT_EQ(m.Dig(At(370, 300), 48, 0), pit);
	ExpectSound(m);
	EXPECT_EQ(DepthOf(m, pit), 48);
	EXPECT_EQ(m.pits.size(), 1u);
	EXPECT_GT(AreaOf(m, pit), 1.4 * kOctagon);
	EXPECT_LT(AreaOf(m, pit), 1.8 * kOctagon);
	EXPECT_EQ(m.SectorAt(Point{ 335, 300 }), pit);

	// [Doruk-Aksoy] One wholly inside changes no wall, only how deep it is.
	const size_t lines = m.lines.size();
	EXPECT_EQ(m.Dig(At(335, 300, kDigSum, 20), 8, 0), pit);
	EXPECT_EQ(m.lines.size(), lines);
	EXPECT_EQ(DepthOf(m, pit), 88);
}

TEST(DigPlan, OneBlastJoinsSeveralPits)
{
	MapModel m = Hall();
	const int first = m.Dig(At(300, 300), 32, 0), second = m.Dig(At(480, 300), 16, 0);
	ASSERT_NE(first, second);
	MapModel nearest = m, alone = m;
	EXPECT_EQ(m.Dig(At(390, 300), 24, 0), first);
	ExpectSound(m);
	EXPECT_EQ(m.pits.size(), 1u);
	EXPECT_TRUE(m.added[second - 2].gone);
	EXPECT_EQ(m.changes.back().dropped, (std::vector<int>{ second }));

	EXPECT_EQ(nearest.Dig(At(400, 300, kDigNearest), 24, 0), second);
	ExpectSound(nearest);
	EXPECT_EQ(nearest.pits.size(), 2u);
	EXPECT_NEAR(AreaOf(nearest, first), kOctagon, 1);

	EXPECT_EQ(alone.Dig(At(390, 300, kDigAlone), 24, 0), -1);
	EXPECT_EQ(alone.Dig(At(300, 380, kDigAlone), 24, 0), first);
}

TEST(DigPlan, PiecesKeepWhatEachBlastCovered)
{
	MapModel m = Hall();
	const int first = m.Dig(At(300, 300), 32, 0);
	const int middle = m.Dig(At(370, 300, kDigPieces | kDigSum), 16, 0);
	ExpectSound(m);
	ASSERT_EQ(m.pits.size(), 3u);
	const int both = m.SectorAt(Point{ 335, 300 });
	EXPECT_EQ(m.SectorAt(Point{ 260, 300 }), first);
	EXPECT_EQ(DepthOf(m, both), 48);
	EXPECT_EQ(DepthOf(m, m.SectorAt(Point{ 410, 300 })), 16);
	EXPECT_EQ(middle, m.SectorAt(Point{ 370, 300 }));
	EXPECT_NEAR(m.pits.at(both).digs.volume, 48 * m.pits.at(both).digs.area, 1);

	// [Doruk-Aksoy] A blast over all of it leaves each piece the sector it was.
	const std::map<int, Pit> before = m.pits;
	m.Dig(At(335, 300, kDigPieces | kDigSum, 160), 10, 0);
	ExpectSound(m);
	EXPECT_EQ(m.pits.size(), 4u);
	for (const std::pair<const int, Pit> &p : before)
		EXPECT_EQ(m.pits.count(p.first), 1u);
	EXPECT_EQ(DepthOf(m, both), 58);
	EXPECT_EQ(DepthOf(m, first), 42);
}

TEST(DigPlan, OnlyNewGroundIsDug)
{
	MapModel m = Hall();
	const int first = m.Dig(At(300, 300), 32, 0);
	const int second = m.Dig(At(380, 300, kDigOnlyNew), 48, 0);
	ExpectSound(m);
	EXPECT_NE(second, first);
	EXPECT_NEAR(AreaOf(m, first), kOctagon, 1);
	EXPECT_LT(AreaOf(m, second), kOctagon);
	EXPECT_EQ(DepthOf(m, first), 32);

	const size_t lines = m.lines.size();
	EXPECT_EQ(m.Dig(At(300, 300, kDigOnlyNew, 20), 99, 0), first);
	EXPECT_EQ(m.lines.size(), lines);
	EXPECT_EQ(DepthOf(m, first), 32);
}

TEST(DigPlan, OnlyTheSameTagJoins)
{
	MapModel m = Hall();
	const int first = m.Dig(At(300, 300), 32, 0);
	EXPECT_EQ(m.Dig(At(370, 300, kDigSameTag, 64, 8), 32, 0), -1);
	EXPECT_EQ(m.Dig(At(370, 300, kDigSameTag, 64, 7), 32, 0), first);
	ExpectSound(m);
}

// [Doruk-Aksoy] A ring of blasts round 500, 500 that leaves ground in its middle until the last closes it.
int Ring(MapModel &m, int flags, double radius, int blasts = 8)
{
	int pit = -1;
	for (int i = 0; i < blasts; i++)
		pit = m.Dig(At(500 + radius * std::cos(i * 6.2831853 / blasts), 500 + radius * std::sin(i * 6.2831853 / blasts), flags), 32, 0);
	return pit;
}

TEST(DigPlan, GroundLeftInsideStaysOrFallsIn)
{
	MapModel stays = Hall(), crumbles = Hall(), big = Hall(), falls = Hall(), held = Hall(), pieces = Hall();
	Ring(stays, 0, 120);
	ExpectSound(stays);
	EXPECT_EQ(stays.SectorAt(Point{ 500, 500 }), 0);

	const int pit = Ring(crumbles, kDigCrumble, 100);
	ExpectSound(crumbles);
	EXPECT_EQ(crumbles.SectorAt(Point{ 500, 500 }), pit);
	EXPECT_EQ(crumbles.pits.size(), 1u);

	// [Doruk-Aksoy] More than a blast's own ground stands unless none may.
	Ring(big, kDigCrumble, 180, 14);
	EXPECT_EQ(big.SectorAt(Point{ 500, 500 }), 0);
	const int all = Ring(falls, kDigNoIslands, 180, 14);
	ExpectSound(falls);
	EXPECT_EQ(falls.SectorAt(Point{ 500, 500 }), all);

	// [Doruk-Aksoy] What stands on it holds it up.
	ASSERT_GE(held.AddSector(ComputePolygon(Point{ 500, 500 }, 12, 4, 0), 3), 0);
	Ring(held, kDigNoIslands, 120);
	ExpectSound(held);
	EXPECT_EQ(held.SectorAt(Point{ 520, 500 }), 0);

	Ring(pieces, kDigPieces | kDigNoIslands, 120);
	ExpectSound(pieces);
	EXPECT_GE(pieces.SectorAt(Point{ 500, 500 }), 2);
}

TEST(DigPlan, ClippedAtTheMapsOwnWalls)
{
	MapModel m = Hall();
	const int pit = m.Dig(At(30, 300, kDigClip), 32, 0);
	ASSERT_EQ(pit, 2);
	ExpectSound(m);
	EXPECT_GT(AreaOf(m, pit), 0.6 * kOctagon);
	EXPECT_LT(AreaOf(m, pit), 0.8 * kOctagon);
	EXPECT_EQ(m.SectorAt(Point{ 1, 300 }), pit);

	// [Doruk-Aksoy] Round a pillar, whose own floor stays, and through a wall into a corner.
	const int round = m.Dig(At(700, 800, kDigClip, 150), 32, 0);
	ExpectSound(m);
	EXPECT_EQ(m.SectorAt(Point{ 800, 800 }), 1);
	EXPECT_EQ(m.SectorAt(Point{ 750, 800 }), round);
	EXPECT_GE(m.Dig(At(1000, 1000, kDigClip, 90), 32, 0), 0);
	ExpectSound(m);
	EXPECT_EQ(m.SectorAt(Point{ 1023, 1023 }), m.SectorAt(Point{ 1000, 1000 }));
}

TEST(DigPlan, AWallInTheWayShieldsWhatIsBehindIt)
{
	// [Doruk-Aksoy] A long thin sector through the middle of a hall, open at neither end within the blast's reach.
	MapModel m = Hall();
	const std::vector<Point> thin = { { 100, 500 }, { 700, 500 }, { 700, 508 }, { 100, 508 } };
	const int wall = m.AddSector(thin, 0);
	ASSERT_GE(wall, 0);
	const int pit = m.Dig(At(400, 480, kDigClip), 32, 0);
	ExpectSound(m);
	EXPECT_EQ(m.SectorAt(Point{ 400, 499 }), pit);
	EXPECT_EQ(m.SectorAt(Point{ 400, 504 }), wall);
	EXPECT_EQ(m.SectorAt(Point{ 400, 512 }), 0);
}

TEST(DigPlan, FloorsOfTheGroundGoIntoAPit)
{
	MapModel m = Hall();
	ASSERT_TRUE(m.AddFloor(0, 1, 1, 255));
	const int first = m.Dig(At(300, 300), 32, 0), second = m.Dig(At(480, 300), 32, 0);
	EXPECT_EQ(m.floors.size(), 3u);
	m.Dig(At(390, 300), 32, 0);
	EXPECT_EQ(m.floors.size(), 2u);
	EXPECT_EQ(m.floors[1].sector, first);
	EXPECT_NE(m.floors[1].sector, second);
}

TEST(DigPlan, RefusedWithoutRoomForItsWalls)
{
	MapModel m = Hall();
	m.sectorCount = 2 + kSpareSectors;
	m.added.resize(kSpareSectors);
	EXPECT_EQ(m.Dig(At(300, 300), 32, 0), -1);
}

TEST(DigPlan, RefusedWhenTooSmallForWalls)
{
	MapModel m = Hall();
	EXPECT_EQ(m.Dig(At(300, 300, 0, 1), 32, 0), -1);
	EXPECT_TRUE(m.changes.empty());
}

TEST(DigPlan, TheMapsOwnLinesStayInsideAPit)
{
	// [Doruk-Aksoy] A line with the hall on both sides, dug at from one side and then the other.
	MapModel m = Hall();
	m.vertices.push_back(Point{ 300, 200 });
	m.vertices.push_back(Point{ 300, 500 });
	m.lines.push_back(ModelLine{ 8, 9, 0, 0, false });
	m.Loaded();
	const int pit = m.Dig(At(270, 350, kDigClip), 32, 0);
	ASSERT_GE(pit, 2);
	EXPECT_EQ(m.Dig(At(330, 350, kDigClip), 32, 0), pit);
	int inside = 0;
	for (const ModelLine &l : m.lines)
		inside += !l.gone && l.like == 8 && l.front == pit && l.back == pit;
	EXPECT_GE(inside, 1);
	ASSERT_TRUE(m.RemoveSector(pit));
	EXPECT_TRUE(m.Live(8));
	EXPECT_EQ(m.SectorAt(Point{ 330, 350 }), 0);
}

TEST(DigPlan, APitTakenAwayIsGroundAgain)
{
	MapModel m = Hall();
	const int pit = m.Dig(At(300, 300), 32, 0);
	EXPECT_TRUE(m.RemoveSector(pit));
	EXPECT_TRUE(m.pits.empty());
	// [Doruk-Aksoy] Not while something else lies in it.
	const int next = m.Dig(At(600, 300), 32, 0), in = m.AddSector(ComputePolygon(Point{ 600, 300 }, 20, 4, 0), 0);
	EXPECT_FALSE(m.RemoveSector(next));
	EXPECT_TRUE(m.RemoveSector(in));
	EXPECT_TRUE(m.RemoveSector(next));
	m.Settle();
	EXPECT_EQ(m.Dig(At(300, 300), 32, 0), pit);
	ExpectSound(m);
}

Blast Rough(Blast b, double jagged, double uneven = 0, int lumps = 0, int seed = 5, int flags = 0)
{
	b.rough.jagged = jagged;
	b.rough.uneven = uneven;
	b.rough.lumps = lumps;
	b.rough.seed = seed;
	b.rough.flags = flags;
	return b;
}

TEST(DigPlan, APieceDugAgainCountsItsFirstDigOnce)
{
	MapModel m = Hall();
	const int first = m.Dig(At(300, 300), 32, 0);
	m.Dig(At(370, 300, kDigPieces | kDigSum), 16, 0);
	EXPECT_EQ(m.Dig(At(335, 300, kDigSum, 120), 8, 0), first);
	ExpectSound(m);
	EXPECT_EQ(m.pits.size(), 1u);
	EXPECT_EQ(DepthOf(m, first), 56);
}

TEST(DigPlan, AJaggedOutlineIsSmallerAndSound)
{
	MapModel m = Hall();
	const int pit = m.DigRough(Rough(At(300, 300), 0.6), 32, 0);
	ASSERT_EQ(pit, 2);
	ExpectSound(m);
	EXPECT_EQ(m.pits.size(), 1u);
	EXPECT_LT(AreaOf(m, pit), 0.9 * kOctagon);
	EXPECT_GT(AreaOf(m, pit), 0.1 * kOctagon);
	EXPECT_EQ(m.SectorAt(Point{ 300, 300 }), pit);
}

TEST(DigPlan, LumpsAreDeeperAndLessDeepThanTheirHole)
{
	MapModel m = Hall();
	const int pit = m.DigRough(Rough(At(300, 300, 0, 120), 0.3, 0.5, 6), 40, 0);
	ASSERT_EQ(pit, 2);
	ExpectSound(m);
	ASSERT_GE(m.pits.size(), 3u);
	int deeper = 0, less = 0;
	for (const std::pair<const int, Pit> &p : m.pits)
	{
		const double depth = DepthOf(m, p.first);
		EXPECT_EQ(p.second.digs.depths, (std::map<int, double>{ { 1, 40.0 } }));
		EXPECT_NEAR(p.second.digs.volume, depth * p.second.digs.area, 1);
		EXPECT_GE(depth, 20);
		EXPECT_LE(depth, 60);
		deeper += depth > 40;
		less += depth < 40;
	}
	EXPECT_EQ(DepthOf(m, pit), 40);
	EXPECT_EQ(m.pits.at(pit).order, 1);
	EXPECT_GE(deeper, 1);
	EXPECT_GE(less, 1);

	// [Doruk-Aksoy] A blast over all of it makes one floor again, the first blast counted once.
	EXPECT_EQ(m.DigRough(At(300, 300, kDigSum, 160), 10, 0), pit);
	ExpectSound(m);
	EXPECT_EQ(m.pits.size(), 1u);
	EXPECT_EQ(DepthOf(m, pit), 50);
}

TEST(DigPlan, LumpsKeepToTheirHoleAndItsLimit)
{
	MapModel m = Hall();
	const int first = m.Dig(At(300, 300), 32, 0);
	const double area = AreaOf(m, first);
	ASSERT_GE(m.DigRough(Rough(At(380, 300, kDigOnlyNew, 100), 0, 1, kMostLumps), 48, 48), 0);
	ExpectSound(m);
	EXPECT_NEAR(AreaOf(m, first), area, 0.01);
	EXPECT_EQ(DepthOf(m, first), 32);
	for (const std::pair<const int, Pit> &p : m.pits)
		EXPECT_LE(DepthOf(m, p.first), 48);

	// [Doruk-Aksoy] Refused as a whole, with no lump left behind.
	const size_t changes = m.changes.size();
	EXPECT_EQ(m.DigRough(Rough(At(20, 600), 0.5, 1, 4), 32, 0), -1);
	EXPECT_EQ(m.changes.size(), changes);
}

TEST(DigPlan, OneSeedMakesOneHole)
{
	MapModel a = Hall(), b = Hall(), c = Hall();
	a.DigRough(Rough(At(300, 300), 0.5, 0.5, 4, 9), 32, 0);
	b.DigRough(Rough(At(300, 300), 0.5, 0.5, 4, 9), 32, 0);
	c.DigRough(Rough(At(300, 300), 0.5, 0.5, 4, 10), 32, 0);
	ASSERT_EQ(a.vertices.size(), b.vertices.size());
	bool other = a.vertices.size() != c.vertices.size();
	for (size_t i = 0; i < a.vertices.size(); i++)
	{
		EXPECT_EQ(a.vertices[i].x, b.vertices[i].x);
		EXPECT_EQ(a.vertices[i].y, b.vertices[i].y);
		other = other || a.vertices[i].x != c.vertices[i].x;
	}
	EXPECT_TRUE(other);
}

// [Doruk-Aksoy] Any blast anywhere by any flags leaves a map that holds together.
TEST(DigPlan, AnyDigsLeaveASoundMap)
{
	int dug = 0, refused = 0;
	for (int seed = 0; seed < 12; seed++)
	{
		std::mt19937 random(seed);
		const auto upTo = [&random](int most) { return int(random() % unsigned(most)); };
		MapModel m = Hall();
		for (int i = 0; i < 40; i++)
		{
			const int flags = upTo(3) | upTo(7) << 2 | (upTo(4) == 0 ? kDigNearest : 0) | upTo(3) << 7 | (seed % 2 != 0 ? kDigClip : 0);
			const Blast b = { Point{ 40.0 + upTo(944), 40.0 + upTo(944) }, 24.0 + upTo(90), 3 + upTo(10), upTo(628) / 100.0, 1 + upTo(3), flags };
			// [Doruk-Aksoy] Every third map is dug roughly.
			const Blast rough = Rough(b, upTo(10) / 10.0, upTo(3) / 2.0, upTo(6), upTo(1000), upTo(4) << 11);
			(m.DigRough(seed % 3 == 2 ? rough : b, 8 + upTo(64), upTo(2) * 96) >= 0 ? dug : refused)++;
			ExpectSound(m);
			if (HasFatalFailure())
				FAIL() << "seed " << seed << " blast " << i << " flags " << flags;
			if (i % 5 == 4)
				m.Settle();
		}
	}
	EXPECT_GT(dug, 4 * refused);
}
