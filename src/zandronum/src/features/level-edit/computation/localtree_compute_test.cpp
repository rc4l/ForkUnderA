// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/localtree_compute.h"
#include "features/level-edit/computation/digplan_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "features/level-patch/spareslots.h"

using namespace zx::leveledit;

namespace {

// [Doruk-Aksoy] A grid of rooms with bent walls and some of its cells void, each wall between two of them one line.
MapModel Rooms(int side, std::mt19937 &random, bool holes)
{
	MapModel m;
	for (int y = 0; y <= side; y++)
	{
		for (int x = 0; x <= side; x++)
			m.vertices.push_back(Point{ x * 128 + int(random() % 40) - 20.0, y * 128 + int(random() % 40) - 20.0 });
	}
	std::vector<int> sectors;
	for (int i = 0; i < side * side; i++)
		sectors.push_back(holes && random() % 5 == 0 ? -1 : m.sectorCount++);
	const auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= side || y >= side ? -1 : sectors[y * side + x]; };
	const auto add = [&m](int a, int b, int right, int left) {
		if (right < 0 && left < 0)
			return;
		m.lines.push_back(right < 0 ? ModelLine{ b, a, left, right, false } : ModelLine{ a, b, right, left, false });
	};
	for (int y = 0; y <= side; y++)
	{
		for (int x = 0; x <= side; x++)
		{
			const int v = y * (side + 1) + x;
			if (y < side)
				add(v, v + side + 1, at(x, y), at(x - 1, y));
			if (x < side)
				add(v, v + 1, at(x, y - 1), at(x, y));
		}
	}
	m.Loaded();
	return m;
}

// [Doruk-Aksoy] Where a car is along a loop of four straights and four bends, and how it stands.
struct Place { Point at; double angle; };
Place PlaceAlong(double way)
{
	const double pi = 3.14159265358979323846, bend = 160, straight[2] = { 448, 192 }, arc = bend * pi / 2;
	way = std::fmod(way, 2 * (straight[0] + straight[1]) + 4 * arc);
	Point at = { bend, 0 };
	for (int side = 0;; side = (side + 1) % 4)
	{
		const double turn = side * pi / 2, c = std::cos(turn), s = std::sin(turn), go = std::min(way, straight[side % 2]);
		at = Point{ at.x + c * go, at.y + s * go };
		way -= go;
		const double part = std::min(way, arc) / bend;
		const Point middle = { at.x - s * bend, at.y + c * bend };
		at = Point{ middle.x + bend * std::sin(turn + part), middle.y - bend * std::cos(turn + part) };
		way -= part * bend;
		if (way <= 0)
			return Place{ at, turn + part };
	}
}

Motion Along(double from, double to)
{
	const Place a = PlaceAlong(from), b = PlaceAlong(to);
	return Motion{ b.at.x - a.at.x, b.at.y - a.at.y, b.angle - a.angle, a.at };
}

// [Doruk-Aksoy] A hall with pillars, a platform and a track round them, and on that two cars with seats, railings and posts in them.
struct Yard
{
	MapModel map;
	std::vector<int> cars, seats;
	double angle = 0;

	Point At(const Point &p) const { return Point{ p.x * std::cos(angle) - p.y * std::sin(angle), p.x * std::sin(angle) + p.y * std::cos(angle) }; }

	// [Doruk-Aksoy] A box as corners that run clockwise, turned and put where a car is; void when `in` is -1.
	int Box(const Place &place, double left, double low, double right, double high, int in, int around)
	{
		const int first = int(map.vertices.size());
		const Point at = At(place.at);
		const double c = std::cos(place.angle + angle), s = std::sin(place.angle + angle);
		for (const Point &p : { Point{ left, low }, Point{ left, high }, Point{ right, high }, Point{ right, low } })
			map.vertices.push_back(ComputeSnapped(Point{ at.x + p.x * c - p.y * s, at.y + p.x * s + p.y * c }));
		for (int i = 0; i < 4; i++)
		{
			const int a = first + i, b = first + (i + 1) % 4;
			map.lines.push_back(in < 0 ? ModelLine{ b, a, around, -1, false } : ModelLine{ a, b, in, around, false });
		}
		return in;
	}

	explicit Yard(double turned = 0) : angle(turned)
	{
		const Place home = { Point{ 0, 0 }, 0 };
		const int hall = Box(home, -200, -160, 1000, 700, map.sectorCount++, -1);
		Box(home, 180, 37, 600, 128, map.sectorCount++, hall);
		Box(home, 300, 200, 332, 232, -1, hall);
		Box(home, 420, 260, 452, 292, -1, hall);
		for (int c = 0; c < 2; c++)
		{
			const Place place = PlaceAlong(420 * c);
			const int car = Box(place, -88, -28, 88, 28, map.sectorCount++, hall);
			cars.push_back(car);
			for (int i = 0; i < 4; i++)
				seats.push_back(Box(place, -72 + i * 40.0, -20, -52 + i * 40.0, -6, map.sectorCount++, car));
			for (int i = 0; i < 2; i++)
				Box(place, -80 + i * 90.0, 23, -10 + i * 90.0, 25, map.sectorCount++, car);
			Box(place, -2, 8, 4, 14, -1, car);
		}
		map.Loaded();
	}
};

TreeRoom RoomFor(const MapModel &m)
{
	const int own = int(m.vertices.size()) + kSpareLines;
	return TreeRoom{ own, own + 4000, 9000, 2500, 2500 };
}

LocalTree TreeOf(const MapModel &m)
{
	LocalTree tree = ComputeEmptyTree(m, RoomFor(m));
	TreeChange change;
	EXPECT_TRUE(tree.Rebuild(m, ComputeEveryLine(m), change));
	return tree;
}

// [Doruk-Aksoy] A map under edit with its tree, and what that was last made from.
struct Edited
{
	MapModel map;
	LocalTree tree;
	TreeChange change;
	std::vector<Point> taken;
	std::vector<TakenLine> takenLines;

	explicit Edited(const MapModel &m) : map(m), tree(TreeOf(m)), taken(m.vertices), takenLines(ComputeTakenLines(m)) {}

	bool Take(const std::vector<int> &touched, const std::vector<std::vector<int>> &groups = {})
	{
		taken.resize(map.vertices.size());
		for (const Change &c : map.changes)
		{
			for (int v : c.kind != Change::kJoin && c.kind != Change::kRemove ? c.vertices : std::vector<int>())
				taken[v] = map.vertices[v];
		}
		const bool made = tree.Rebuild(map, ComputeTreeMoves(map, taken, takenLines, touched), change, groups);
		map.Settle();
		taken = map.vertices;
		takenLines = ComputeTakenLines(map);
		return made && change.Sound() && !ComputeTreeFaults(tree, map).Any();
	}

	bool Move(const std::vector<Placed> &placed)
	{
		std::vector<int> touched;
		for (const Placed &p : placed)
			touched.push_back(p.vertex);
		return !map.Move(placed) || Take(touched);
	}

	bool Shift(int sector, const Motion &motion)
	{
		std::vector<Placed> placed;
		for (int v : map.SectorVertices(sector))
			placed.push_back(Placed{ v, ComputeSnapped(ComputeMoved(map.vertices[v], motion)) });
		return Move(placed);
	}

	bool Split(int line, double part) { return map.Split(line, part) < 0 || Take({}); }
	bool Add(const Point &centre, double radius, int corners) { return map.AddSector(ComputePolygon(centre, radius, corners, 0.3), 0) < 0 || Take({}); }
	bool Join(int vertex) { return !map.RemoveVertex(vertex) || Take({}); }
	bool Dig(const Blast &blast) { return map.Dig(blast, 16, 0) < 0 || Take({}); }
	bool Remove(int sector) { return !map.RemoveSector(sector) || Take({}); }
};

// [Doruk-Aksoy] Leaves a tree no node but those it has in use.
void KeepUsedNodes(LocalTree &tree)
{
	std::vector<int> at(tree.nodes.size(), -1);
	std::vector<TreeNode> kept;
	for (size_t i = 0; i < tree.nodes.size(); i++)
	{
		if (tree.nodes[i].up < 0 && int(i) != tree.root)
			continue;
		at[i] = int(kept.size());
		kept.push_back(tree.nodes[i]);
	}
	for (TreeNode &n : kept)
	{
		for (int &child : n.child)
			child = child >= 0 ? at[child] : child;
	}
	tree.root = at[tree.root];
	tree.nodes.swap(kept);
	tree.Adopt();
}

// [Doruk-Aksoy] A car jostled between walls that nearly touch it and stand nearly as it does; how often the tree said it could not follow, or -1 when it was wrong without saying so.
int Squeeze(unsigned int seed)
{
	std::mt19937 random(seed);
	const auto some = [&random](double most) { return (double(random() % 20001) / 10000 - 1) * most; };
	Yard yard(some(3));
	std::vector<int> group = yard.map.SectorsWithin(yard.cars[0]);
	std::sort(group.begin(), group.end());
	const Place car = PlaceAlong(0);
	for (int i = 0; i < 4; i++)
	{
		const double gap = 0.7 + some(0.55), turn = some(0.004);
		const Place beside = { Point{ car.at.x + (i < 2 ? some(50) : i == 2 ? -92 - gap : 92 + gap), car.at.y + (i == 0 ? -31 - gap : i == 1 ? 31 + gap : some(10)) }, turn };
		yard.Box(beside, i < 2 ? -30 : -4, i < 2 ? -3 : -14, i < 2 ? 30 : 4, i < 2 ? 3 : 14, random() % 2 ? -1 : yard.map.sectorCount++, 0);
	}
	yard.map.Loaded();
	Edited e(yard.map);
	int unsound = 0;
	for (int step = 0; step < 40; step++)
	{
		const std::vector<int> moved = e.map.MoveWhole(group, Motion{ some(0.4), some(0.4), some(0.004), yard.At(car.at) });
		if (moved.empty() || e.Take(moved, { group }))
			continue;
		if (e.change.Sound())
			return -1;
		unsound++;
		e.tree = TreeOf(e.map);
	}
	return unsound;
}

// [Doruk-Aksoy] Sixty edits of every kind on rooms made from a seed, or until not even a whole tree can be made; how many times the tree said it could not make them.
int RandomEdits(unsigned int seed)
{
	int unsound = 0;
	const int cells = 3 + int(seed % 3), side = cells * 128;
	std::mt19937 random(seed);
	Edited e(Rooms(cells, random, true));
	for (int step = 0; step < 60; step++)
	{
		const int kind = int(random() % 10);
		bool whole = true;
		if (kind == 0)
		{
			const int line = int(random() % e.map.lines.size());
			whole = e.Split(line, 0.1 + random() % 80 / 100.0);
		}
		else if (kind == 1)
		{
			const Point centre = { double(random() % side), double(random() % side) };
			const double radius = 10 + random() % 30;
			whole = e.Add(centre, radius, 3 + int(random() % 6));
		}
		else if (kind == 2 && e.map.vertices.size() > size_t(e.map.LoadedVertices()))
			whole = e.Join(e.map.LoadedVertices() + int(random() % (e.map.vertices.size() - e.map.LoadedVertices())));
		else if (kind == 3 && e.map.sectorCount > e.map.LoadedSectors())
			whole = e.Remove(e.map.LoadedSectors() + int(random() % (e.map.sectorCount - e.map.LoadedSectors())));
		else if (kind < 8)
		{
			const int v = int(random() % e.map.vertices.size());
			const double reach = kind < 6 ? 0.3 : 30;
			whole = e.Move({ Placed{ v, ComputeSnapped(Point{ e.map.vertices[v].x + (int(random() % 200) - 100) / 100.0 * reach,
				e.map.vertices[v].y + (int(random() % 200) - 100) / 100.0 * reach }) } });
		}
		else
		{
			const Motion motion = { int(random() % 20) - 10.0, int(random() % 20) - 10.0, kind == 9 ? 0.02 : 0, Point{ side / 2.0, side / 2.0 } };
			whole = e.Shift(int(random() % e.map.sectorCount), motion);
		}
		if (whole)
			continue;
		// [Doruk-Aksoy] A tree with a fault has said so, and the map is made whole again.
		EXPECT_FALSE(e.change.Sound()) << "seed " << seed << " step " << step;
		unsound++;
		e.tree = TreeOf(e.map);
		if (ComputeTreeFaults(e.tree, e.map).Any())
			break;
	}
	return unsound;
}

} // namespace

TEST(LocalTree, CarsSqueezeBetweenWallsAHairApart)
{
	for (unsigned int seed : { 0u, 1u, 2u, 101u })
		EXPECT_EQ(Squeeze(seed), 0) << seed;
}

// [Doruk-Aksoy] Cars that share the walls between them, some of them moved as one or as a group each; how often the tree said it could not follow, or -1 when it was wrong without saying so.
int Row(unsigned int seed)
{
	std::mt19937 random(seed);
	const auto some = [&random](double most) { return (double(random() % 20001) / 10000 - 1) * most; };
	Yard yard(some(3));
	MapModel &map = yard.map;
	const Point corner = { PlaceAlong(0).at.x + 260, 400 };
	const int cars = 2 + int(random() % 3), low = int(map.vertices.size());
	for (int c = 0; c <= cars; c++)
	{
		const double lean = some(12);
		map.vertices.push_back(ComputeSnapped(yard.At(Point{ corner.x + c * 100 + lean, corner.y })));
		map.vertices.push_back(ComputeSnapped(yard.At(Point{ corner.x + c * 100 - lean, corner.y + 60 + some(10) })));
	}
	std::vector<int> ids;
	for (int c = 0; c < cars; c++)
	{
		const int at = low + c * 2;
		ids.push_back(map.sectorCount++);
		map.lines.push_back(ModelLine{ at + 1, at + 3, ids[c], 0, false });
		map.lines.push_back(ModelLine{ at + 2, at, ids[c], 0, false });
		map.lines.push_back(ModelLine{ at, at + 1, ids[c], c > 0 ? ids[c - 1] : 0, false });
	}
	map.lines.push_back(ModelLine{ low + cars * 2 + 1, low + cars * 2, ids.back(), 0, false });
	for (int c = 0; c < cars; c++)
	{
		for (int i = int(random() % 3); i > 0; i--)
			yard.Box(Place{ Point{ corner.x + c * 100 + 25 + i * 17, corner.y + 24 + some(6) }, some(1) }, -5, -5, 5, 5, random() % 3 ? map.sectorCount++ : -1, ids[c]);
	}
	map.Loaded();
	Edited e(map);
	int unsound = 0;
	for (int step = 0; step < 25; step++)
	{
		const size_t from = random() % cars, count = 1 + random() % (cars - from);
		std::vector<int> all;
		std::vector<std::vector<int>> groups;
		for (size_t c = from; c < from + count; c++)
		{
			groups.push_back(e.map.SectorsWithin(ids[c]));
			std::sort(groups.back().begin(), groups.back().end());
			all.insert(all.end(), groups.back().begin(), groups.back().end());
		}
		std::sort(all.begin(), all.end());
		const double much = count == size_t(cars) ? 5 : 1.5;
		const std::vector<int> moved = e.map.MoveWhole(all, Motion{ some(much), some(much), some(0.03), yard.At(Point{ corner.x + 150, corner.y + 30 }) });
		// [Doruk-Aksoy] The same cars as one group at times, or the last of them as lines on their own.
		if (random() % 3 == 0)
			groups = { all };
		if (random() % 4 == 0)
			groups.pop_back();
		if (moved.empty() || e.Take(moved, groups))
			continue;
		if (e.change.Sound())
			return -1;
		unsound++;
		e.tree = TreeOf(e.map);
	}
	return unsound;
}

TEST(LocalTree, CarsThatShareWallsMoveTogetherAndApart)
{
	// [Doruk-Aksoy] The later ones have parts that fold away between two others, and a wall whose vertices another car took.
	std::vector<unsigned int> seeds = { 104, 126, 327, 869, 1955, 2016 };
	for (unsigned int seed = 0; seed < 24; seed++)
		seeds.push_back(seed);
	for (unsigned int seed : seeds)
		EXPECT_EQ(Row(seed), 0) << seed;
}

TEST(LocalTree, ACarOpenOnOneSideHasNoCoreToKeep)
{
	Yard yard;
	const int car = yard.cars[0];
	for (ModelLine &l : yard.map.lines)
	{
		if (l.front == car && l.back == 0)
		{
			l.front = 0;
			break;
		}
	}
	yard.map.Loaded();
	Edited e(yard.map);
	const std::vector<int> group = { car };
	const std::vector<int> moved = e.map.MoveWhole(group, Motion{ 2, 0, 0, Point{ 0, 0 } });
	ASSERT_FALSE(moved.empty());
	e.Take(moved, { group });
	EXPECT_TRUE(e.change.cores.empty());
}

TEST(LocalTree, HoldsEverySectorOfAMap)
{
	std::mt19937 random(1);
	const MapModel m = Rooms(4, random, true);
	const LocalTree tree = TreeOf(m);
	const TreeFaults faults = ComputeTreeFaults(tree, m);
	EXPECT_FALSE(faults.Any());
	EXPECT_LT(faults.worst, 1);
	EXPECT_GE(faults.leaves, m.sectorCount);
	EXPECT_GT(faults.segs, 4 * m.sectorCount - 1);
	for (int y = 0; y < 4; y++)
	{
		for (int x = 0; x < 4; x++)
		{
			const Point middle = { x * 128 + 64.0, y * 128 + 64.0 };
			const int sector = m.SectorAt(middle);
			EXPECT_TRUE(sector < 0 || tree.leaves[tree.LeafAt(middle)].sector == sector);
		}
	}
}

TEST(LocalTree, RebuildsOnlyWhatALineTouches)
{
	std::mt19937 random(2);
	Edited e(Rooms(12, random, false));
	const TreeFaults before = ComputeTreeFaults(e.tree, e.map);
	ASSERT_TRUE(e.Move({ Placed{ 0, Point{ e.map.vertices[0].x + 5, e.map.vertices[0].y + 3 } } }));
	EXPECT_GE(e.change.cells, 1);
	EXPECT_EQ(e.change.cells, int(e.change.parts.size()));
	EXPECT_LT(int(e.change.leaves.size()), before.leaves / 3);
	EXPECT_LT(int(e.change.segs.size()), before.segs / 2);
	EXPECT_LT(e.change.nodes.size(), 60u);
	for (const TreePart &part : e.change.parts)
		EXPECT_FALSE(part.leaves.empty());
}

TEST(LocalTree, AnAddedSectorComesAndGoes)
{
	std::mt19937 random(3);
	Edited e(Rooms(3, random, false));
	const int spare = e.tree.SpareSegs();
	const int sector = e.map.sectorCount;
	for (int i = 0; i < 40; i++)
	{
		ASSERT_TRUE(e.Add(Point{ 192, 192 }, 30, 8));
		EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(Point{ 192, 192 })].sector, sector);
		ASSERT_TRUE(e.Split(e.map.LinesOfSector(sector)[0], 0.5));
		ASSERT_TRUE(e.Shift(sector, Motion{ 3, -4, 0.2, Point{ 192, 192 } }));
		ASSERT_TRUE(e.Join(e.map.LoadedVertices() + 8));
		ASSERT_TRUE(e.Remove(sector));
		EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(Point{ 192, 192 })].sector, e.map.SectorAt(Point{ 192, 192 }));
	}
	EXPECT_EQ(e.map.sectorCount, sector + 1);
	EXPECT_NEAR(e.tree.SpareSegs(), spare, 60);
}

// [Doruk-Aksoy] A hall with a pillar and a room beside it through a long opening.
MapModel DigHall()
{
	MapModel m;
	m.vertices = { { 0, 0 }, { 0, 1024 }, { 1024, 1024 }, { 1024, 0 }, { 1500, 0 }, { 1500, 1024 }, { 700, 700 }, { 764, 700 }, { 764, 764 }, { 700, 764 } };
	m.lines = { { 0, 1, 0, -1, false }, { 1, 2, 0, -1, false }, { 2, 3, 0, 1, false }, { 3, 0, 0, -1, false }, { 2, 5, 1, -1, false }, { 5, 4, 1, -1, false }, { 4, 3, 1, -1, false },
		{ 6, 7, 0, -1, false }, { 7, 8, 0, -1, false }, { 8, 9, 0, -1, false }, { 9, 6, 0, -1, false } };
	m.sectorCount = 2;
	m.Loaded();
	return m;
}

TEST(LocalTree, PitsMeetMergeAndAreFilled)
{
	Edited e(DigHall());
	const auto at = [](double x, double y, int flags) { return Blast{ Point{ x, y }, 64, 8, 0.2, 1, flags }; };
	EXPECT_TRUE(e.Dig(at(200, 200, 0)));
	EXPECT_TRUE(e.Dig(at(380, 200, 0)));
	ASSERT_EQ(e.map.pits.size(), 2u);
	const int second = e.map.pits.rbegin()->first;
	// [Doruk-Aksoy] One joins both, so the walls of the second are the first's though the blast never met most of them.
	const std::vector<int> walls = e.map.LinesOfSector(second);
	EXPECT_TRUE(e.Dig(at(290, 200, 0)));
	ASSERT_EQ(e.map.pits.size(), 1u);
	for (size_t s = 0; s < e.tree.segs.size(); s++)
	{
		if (std::count(walls.begin(), walls.end(), e.tree.segs[s].line) != 0 && e.tree.leaves[e.tree.segs[s].leaf].count > 0)
		{
			EXPECT_EQ(std::count(e.change.segs.begin(), e.change.segs.end(), int(s)), 1) << s;
		}
	}
	EXPECT_TRUE(e.Dig(at(1000, 500, kDigClip | kDigPieces)));
	EXPECT_TRUE(e.Dig(at(960, 560, kDigClip | kDigPieces)));
	EXPECT_EQ(e.map.pits.size(), 4u);
	while (!e.map.pits.empty())
		ASSERT_TRUE(e.Remove(e.map.pits.begin()->first));
	EXPECT_EQ(e.map.lines[2].front, 0);
	EXPECT_EQ(e.map.SectorAt(Point{ 290, 200 }), 0);

	// [Doruk-Aksoy] Several in one tic, one over another.
	for (int i = 0; i < 5; i++)
		EXPECT_GE(e.map.Dig(at(300 + 40.0 * i, 400, i == 4 ? int(kDigNoIslands) : 0), 16, 0), 0);
	EXPECT_GE(e.map.Dig(Blast{ Point{ 300, 400 }, 100, 9, 0, 1, 0 }, 16, 0), 0);
	EXPECT_TRUE(e.Take({}));
}

TEST(LocalTree, StaysWholeThroughAnyDigs)
{
	int dug = 0;
	for (int seed = 0; seed < 8; seed++)
	{
		std::mt19937 random(seed);
		const auto upTo = [&random](int most) { return int(random() % unsigned(most)); };
		Edited e(DigHall());
		for (int tic = 0; tic < 30; tic++)
		{
			for (int i = upTo(3); i >= 0; i--)
			{
				const Blast b = { Point{ 40.0 + upTo(1400), 40.0 + upTo(944) }, 24.0 + upTo(90), 3 + upTo(10), upTo(628) / 100.0, 1, upTo(3) | upTo(3) << 7 | (seed % 2 != 0 ? kDigClip : 0) };
				dug += e.map.Dig(b, 16, 0) >= 0;
			}
			if (upTo(4) == 0 && !e.map.pits.empty())
				e.map.RemoveSector(std::next(e.map.pits.begin(), upTo(int(e.map.pits.size())))->first);
			ASSERT_TRUE(e.Take({})) << "seed " << seed << " tic " << tic << " sound " << e.change.Sound();
		}
	}
	EXPECT_GT(dug, 200);
}

TEST(LocalTree, SectorsComeAndGoInTheVoid)
{
	std::mt19937 random(5);
	Edited e(Rooms(3, random, true));
	const int first = e.map.sectorCount;
	const TreeFaults before = ComputeTreeFaults(e.tree, e.map);
	for (int i = 0; i < 30; i++)
	{
		const Point far = { 900, 200.0 + i }, near = { 192, -60 };
		ASSERT_TRUE(e.Add(far, 32, 4)) << i;
		ASSERT_TRUE(e.Add(near, 20, 6)) << i;
		ASSERT_EQ(e.map.sectorCount, first + 2);
		EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(far)].sector, e.map.SectorAt(far));
		EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(near)].sector, e.map.SectorAt(near));
		ASSERT_TRUE(e.Shift(first, Motion{ 7, -40, 0.2, far })) << i;
		ASSERT_TRUE(e.Shift(first + 1, Motion{ 5, -4, 0.2, near })) << i;
		ASSERT_TRUE(e.Remove(first)) << i;
		ASSERT_TRUE(e.Remove(first + 1)) << i;
	}
	EXPECT_NEAR(ComputeTreeFaults(e.tree, e.map).segs, before.segs, 40);
}

TEST(LocalTree, SectorsComeAndGoInHolesOfABigMap)
{
	std::mt19937 random(6);
	Edited e(Rooms(16, random, true));
	const int first = e.map.sectorCount;
	int holes = 0;
	for (int i = 0; i < 256; i++)
	{
		const Point middle = { i % 16 * 128 + 64.0, i / 16 * 128 + 64.0 };
		if (e.map.SectorAt(middle) >= 0)
			continue;
		holes++;
		ASSERT_TRUE(e.Add(middle, 24, 4)) << i;
		ASSERT_EQ(e.tree.leaves[e.tree.LeafAt(middle)].sector, first) << i;
		ASSERT_TRUE(e.Remove(first)) << i;
	}
	EXPECT_GT(holes, 20);
}

TEST(LocalTree, StaysWholeThroughRandomEdits)
{
	int unsound = 0;
	for (unsigned int seed = 1; seed <= 24; seed++)
		unsound += RandomEdits(seed);
	EXPECT_LE(unsound, 2);
}

TEST(LocalTree, WallsAHairApartAreDrawnTogetherOrSaidToBeUnsound)
{
	// [Doruk-Aksoy] Seeds that bring walls within a hundredth of a unit of each other: the first comes out whole, the other asks for a rebuild.
	EXPECT_EQ(RandomEdits(553), 0);
	EXPECT_GT(RandomEdits(1695), 0);
}

TEST(LocalTree, PillarsComeAndGoInAnOpenHall)
{
	MapModel hall;
	hall.vertices = { { 0, 0 }, { 0, 2048 }, { 2048, 2048 }, { 2048, 0 } };
	hall.lines = { { 0, 1, 0, -1, false }, { 1, 2, 0, -1, false }, { 2, 3, 0, -1, false }, { 3, 0, 0, -1, false } };
	hall.sectorCount = 1;
	hall.Loaded();
	// [Doruk-Aksoy] The second seed also joins a wall whose parts are a leaf's last edge and its first.
	for (unsigned int seed : { 7u, 114u })
	{
		std::mt19937 random(seed);
		Edited e(hall);
		for (int step = 0; step < 400; step++)
		{
			const int kind = int(random() % 5);
			const Point at = { 40 + double(random() % 1960), 40 + double(random() % 1960) };
			const int sector = 1 + int(random() % std::max(e.map.sectorCount - 1, 1));
			if (kind < 2 || (step < 60 && kind == 2))
				ASSERT_TRUE(e.Add(at, 30, 3 + step % 4)) << step;
			else if (kind == 2)
				ASSERT_TRUE(e.Remove(sector)) << step;
			else
				ASSERT_TRUE(e.Shift(sector, Motion{ at.x / 20 - 50, at.y / 20 - 50, 0.1, at })) << step;
		}
		EXPECT_GT(e.map.sectorCount, 40);
	}
}

TEST(LocalTree, GivesTheVoidBackWhenItsOnlySectorGoes)
{
	// [Doruk-Aksoy] The last vertex, which no line has, puts the root's line past the hall, so nothing at all is on its right.
	MapModel hall;
	hall.vertices = { { 0, 0 }, { 0, 512 }, { 512, 512 }, { 512, 0 }, { 4000, 0 } };
	hall.lines = { { 0, 1, 0, -1, false }, { 1, 2, 0, -1, false }, { 2, 3, 0, -1, false }, { 3, 0, 0, -1, false } };
	hall.sectorCount = 1;
	hall.Loaded();
	Edited e(hall);
	const Point far = { 1500, 256 };
	for (int i = 0; i < 3; i++)
	{
		ASSERT_TRUE(e.Add(far, 32, 4));
		EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(far)].sector, 1);
		EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(far)].count, 4);
		ASSERT_TRUE(e.Remove(1));
		EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(far)].count, 0);
	}
}

TEST(LocalTree, KeepsAPartWithNoRoomInItEmpty)
{
	// [Doruk-Aksoy] A second node on the root's own line, as a map's nodes may have, with an empty leaf on the side the root cut away.
	std::mt19937 random(6);
	Edited e(Rooms(11, random, false));
	TreeNode &top = e.tree.nodes[e.tree.root];
	const int side = e.tree.nodes[top.child[0]].segs > e.tree.nodes[top.child[1]].segs ? 0 : 1;
	int node = 0, leaf = 0;
	while (e.tree.nodes[node].up >= 0 || node == e.tree.root)
		node++;
	while (e.tree.leaves[leaf].up >= 0)
		leaf++;
	e.tree.leaves[leaf] = TreeLeaf();
	TreeNode again = top;
	again.child[1 - side] = ~leaf;
	again.box[1 - side] = Box{ 1, 0, 1, 0 };
	e.tree.nodes[node] = again;
	top.child[side] = node;
	e.tree.Adopt();
	ASSERT_FALSE(ComputeTreeFaults(e.tree, e.map).Any());
	const Point across = { again.x, 704 };
	const int first = e.map.sectorCount;
	ASSERT_TRUE(e.Add(across, 12, 6));
	ASSERT_EQ(e.map.sectorCount, first + 1);
	EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(Point{ across.x + 4, across.y })].sector, first);
	EXPECT_EQ(e.tree.leaves[e.tree.LeafAt(Point{ across.x - 4, across.y })].sector, first);
	EXPECT_TRUE(e.Remove(first));
}

TEST(LocalTree, AdoptsATreeAsItIs)
{
	std::mt19937 random(6);
	Edited e(Rooms(4, random, true));
	ASSERT_TRUE(e.Move({ Placed{ 6, Point{ e.map.vertices[6].x + 9, e.map.vertices[6].y - 7 } } }));
	const int spare = e.tree.SpareSegs(), under = e.tree.nodes[e.tree.root].segs;
	e.tree.Adopt();
	EXPECT_EQ(e.tree.SpareSegs(), spare);
	EXPECT_EQ(e.tree.nodes[e.tree.root].segs, under);
	EXPECT_FALSE(ComputeTreeFaults(e.tree, e.map).Any());
	EXPECT_TRUE(e.Add(Point{ 256, 256 }, 12, 5));
}

TEST(LocalTree, NamesThePartitionsOfATreeItDidNotMake)
{
	// [Doruk-Aksoy] A level's own tree says nothing of whose lines it is parted along, and one laid along a car's side cut every car while the train ran straight.
	Yard yard;
	Edited e(yard.map);
	std::vector<int> was;
	for (TreeNode &n : e.tree.nodes)
	{
		was.push_back(n.line);
		n.line = -1;
	}
	e.tree.NamePartitions();
	int named = 0;
	for (size_t i = 0; i < was.size(); i++)
	{
		if (was[i] >= 0)
			named += e.tree.nodes[i].line == was[i];
		else
			EXPECT_EQ(e.tree.nodes[i].line, -1) << i;
	}
	const int all = int(std::count_if(was.begin(), was.end(), [](int line) { return line >= 0; }));
	EXPECT_GT(all, 40);
	EXPECT_GE(named, all * 9 / 10);
}

TEST(LocalTree, JoinsAnEdgeThatStartsAnywhere)
{
	// [Doruk-Aksoy] Another builder's leaves may list their segs from the middle of a side.
	std::mt19937 random(9);
	Edited e(Rooms(4, random, true));
	for (int round = 0; round < 12; round++)
	{
		ASSERT_TRUE(e.Add(Point{ 256, 256 }, 40, 7)) << round;
		std::vector<int> now(e.tree.segs.size());
		for (size_t i = 0; i < now.size(); i++)
			now[i] = int(i);
		const std::vector<TreeSeg> was = e.tree.segs;
		for (const TreeLeaf &leaf : e.tree.leaves)
		{
			for (int i = 0; i < leaf.count; i++)
				now[leaf.first + i] = leaf.first + (i + leaf.count - 1) % leaf.count;
		}
		for (size_t i = 0; i < was.size(); i++)
		{
			e.tree.segs[now[i]] = was[i];
			if (was[i].partner >= 0)
				e.tree.segs[now[i]].partner = now[was[i].partner];
		}
		e.tree.Adopt();
		ASSERT_TRUE(e.Remove(e.map.sectorCount - 1)) << round;
	}
}

TEST(LocalTree, SaysWhenThereIsNoRoomLeft)
{
	std::mt19937 random(4);
	const MapModel m = Rooms(3, random, false);
	const TreeRoom room = RoomFor(m);
	TreeChange change;
	LocalTree noNodes = ComputeEmptyTree(m, TreeRoom{ room.own, room.vertices, room.segs, room.leaves, 5 });
	EXPECT_FALSE(noNodes.Rebuild(m, ComputeEveryLine(m), change));
	LocalTree noLeaves = ComputeEmptyTree(m, TreeRoom{ room.own, room.vertices, room.segs, 4, room.nodes });
	EXPECT_FALSE(noLeaves.Rebuild(m, ComputeEveryLine(m), change));
	LocalTree noSegs = ComputeEmptyTree(m, TreeRoom{ room.own, room.vertices, 20, room.leaves, room.nodes });
	EXPECT_FALSE(noSegs.Rebuild(m, ComputeEveryLine(m), change));
	LocalTree noVertices = ComputeEmptyTree(m, TreeRoom{ room.own, room.own + 1, room.segs, room.leaves, room.nodes });
	EXPECT_FALSE(noVertices.Rebuild(m, ComputeEveryLine(m), change));
}

TEST(LocalTree, SaysWhenThereIsNoRoomLeftForACar)
{
	Yard yard;
	yard.map.Loaded();
	Edited e(yard.map);
	std::vector<int> group = e.map.SectorsWithin(yard.cars[0]);
	std::sort(group.begin(), group.end());
	bool room = true;
	for (int step = 0; step < 20 && room; step++)
	{
		const std::vector<int> moved = e.map.MoveWhole(group, step == 0 ? Motion{ 0, -60, 0, Point{ 0, 0 } } : Motion{ 0, 0, 0.1, Point{ PlaceAlong(0).at.x, -60 } });
		ASSERT_FALSE(moved.empty());
		room = e.Take(moved, { group });
		if (step == 0)
			KeepUsedNodes(e.tree);
	}
	EXPECT_FALSE(room);
}

TEST(LocalTree, NamesALeafAmidOneSectorsOwnLines)
{
	// [Doruk-Aksoy] A room with a free line in it that has the room on both sides, moved about.
	MapModel m;
	m.vertices = { { 0, 0 }, { 0, 512 }, { 512, 512 }, { 512, 0 }, { 100, 100 }, { 300, 320 } };
	m.lines = { { 0, 1, 0, -1, false }, { 1, 2, 0, -1, false }, { 2, 3, 0, -1, false }, { 3, 0, 0, -1, false }, { 4, 5, 0, 0, false } };
	m.sectorCount = 1;
	m.Loaded();
	Edited e(m);
	EXPECT_FALSE(ComputeTreeFaults(e.tree, e.map).Any());
	EXPECT_TRUE(e.Move({ Placed{ 4, Point{ 400, 90 } } }));
	EXPECT_TRUE(e.Shift(0, Motion{ 7, 9, 0.4, Point{ 256, 256 } }));
}

TEST(LocalTree, CarsGoRoundATrack)
{
	for (const double speed : { 5.3, 13.0, 31.7 })
	{
		Yard yard;
		Edited e(yard.map);
		double at = 0;
		int tries = 0, kept = 0, made = 0;
		for (int step = 0; step < 150; step++, at += speed)
		{
			std::vector<int> touched;
			std::vector<std::vector<int>> groups;
			for (size_t c = 0; c < yard.cars.size(); c++)
			{
				groups.push_back(e.map.SectorsWithin(yard.cars[c]));
				std::sort(groups.back().begin(), groups.back().end());
				const std::vector<int> moved = e.map.MoveWhole(groups.back(), Along(at + 420 * double(c), at + speed + 420 * double(c)));
				ASSERT_FALSE(moved.empty()) << speed << " step " << step << " car " << c;
				touched.insert(touched.end(), moved.begin(), moved.end());
			}
			ASSERT_TRUE(e.Take(touched, groups)) << speed << " step " << step;
			tries += e.change.tries;
			kept += int(e.change.cores.size());
			made += int(e.change.leaves.size());
		}
		EXPECT_LE(tries, 160) << speed;
		// [Doruk-Aksoy] All but where a car crosses the tree's root, which stays and goes through the yard's middle.
		EXPECT_GE(kept, 240) << speed;
		EXPECT_LE(made, 9000) << speed;
	}
}

TEST(LocalTree, ACarWhoseInsideChangesIsWorkedOutAgain)
{
	Yard yard;
	Edited e(yard.map);
	std::vector<int> group = e.map.SectorsWithin(yard.cars[0]);
	std::sort(group.begin(), group.end());
	const int seat = yard.seats[0], door = e.map.LinesOfSector(seat)[0];
	double at = 0;
	const auto go = [&](const std::vector<int> &also, std::vector<std::vector<int>> groups) {
		std::vector<int> touched = e.map.MoveWhole(group, Along(at, at + 9));
		EXPECT_FALSE(touched.empty());
		at += 9;
		touched.insert(touched.end(), also.begin(), also.end());
		groups.push_back(group);
		return e.Take(touched, groups);
	};
	EXPECT_TRUE(go({}, {}));
	EXPECT_TRUE(go({}, {}));
	// [Doruk-Aksoy] A seat that goes elsewhere in the car, which the car's own division can't follow.
	const std::vector<int> moved = e.map.MoveWhole({ seat }, Motion{ 3, 2, 0, Point{ 0, 0 } });
	ASSERT_FALSE(moved.empty());
	EXPECT_TRUE(go(moved, { { seat } }));
	EXPECT_TRUE(go({}, { group }));
	// [Doruk-Aksoy] A wall of it made two, and one again.
	const int vertex = e.map.Split(door, 0.5);
	ASSERT_GE(vertex, 0);
	EXPECT_TRUE(go({}, {}));
	EXPECT_TRUE(go({}, {}));
	ASSERT_TRUE(e.map.RemoveVertex(vertex));
	EXPECT_TRUE(go({}, {}));
	EXPECT_TRUE(go({}, {}));
	// [Doruk-Aksoy] It stands while a pillar comes far from it, and while one of its walls is made two.
	ASSERT_TRUE(e.Add(Point{ 800, 500 }, 20, 5));
	EXPECT_TRUE(go({}, {}));
	ASSERT_TRUE(e.Split(door, 0.5));
	EXPECT_TRUE(go({}, {}));
}

TEST(LocalTree, FaultsAreFound)
{
	std::mt19937 random(5);
	const MapModel m = Rooms(3, random, false);
	const LocalTree good = TreeOf(m);
	const int leaf = good.LeafAt(Point{ 192, 192 }), first = good.leaves[leaf].first;
	ASSERT_GE(good.leaves[leaf].count, 3);
	const auto faults = [&m](const LocalTree &t) { return ComputeTreeFaults(t, m); };

	LocalTree t = good;
	t.segs[first].v2 = t.segs[first].v1;
	EXPECT_EQ(faults(t).open, 1);
	EXPECT_TRUE(faults(t).Any());
	t = good;
	std::swap(t.segs[first], t.segs[first + 1]);
	EXPECT_GT(faults(t).partners, 0);
	t = good;
	t.segs[first].partner = -1;
	EXPECT_EQ(faults(t).alone, 1);
	t = good;
	t.leaves[leaf].up ^= 1;
	EXPECT_EQ(faults(t).links, 1);
	t = good;
	t.nodes[t.nodes[t.root].child[0]].up = -1;
	EXPECT_EQ(faults(t).links, 1);
	t = good;
	t.leaves[leaf].sector = (t.leaves[leaf].sector + 1) % m.sectorCount;
	EXPECT_EQ(faults(t).areas, 2);
	EXPECT_GT(faults(t).worst, 100);
	t = good;
	const int bent = t.segs[first].v2;
	t.vertices[bent].at = Point{ 192, 192 };
	EXPECT_GT(faults(t).bent, 0);
}

// [Doruk-Aksoy] What one tic did to a square room in every order: each line the map must learn of once, with where it had it.
TEST(TreeMoves, NameWhatOneTicChanged)
{
	MapModel m;
	m.vertices = { { 0, 0 }, { 0, 512 }, { 512, 512 }, { 512, 0 } };
	for (int i = 0; i < 4; i++)
		m.lines.push_back(ModelLine{ i, (i + 1) % 4, 0, -1, false });
	m.sectorCount = 1;
	m.Loaded();
	std::vector<Point> taken = m.vertices;
	const std::vector<TakenLine> before = ComputeTakenLines(m);
	const auto note = [&]() {
		taken.resize(m.vertices.size());
		for (int v : m.changes.back().vertices)
			taken[v] = m.vertices[v];
	};

	// [Doruk-Aksoy] Made and gone again within the tic is nothing at all.
	const int pit = m.AddSector(ComputePolygon(Point{ 256, 256 }, 64, 4, 0), 0);
	note();
	ASSERT_TRUE(m.RemoveSector(pit));
	EXPECT_TRUE(ComputeTreeMoves(m, taken, before, {}).empty());

	const int vertex = m.Split(0, 0.5);
	note();
	ASSERT_GE(vertex, 0);
	const int rest = m.changes.back().lines[0];
	std::vector<TreeMove> moves = ComputeTreeMoves(m, taken, before, {});
	ASSERT_EQ(moves.size(), 2u);
	EXPECT_EQ(moves[0].line, 0);
	EXPECT_EQ(moves[0].was.b.y, 512) << "whole, as the map has it";
	EXPECT_FALSE(moves[0].made || moves[0].gone);
	EXPECT_EQ(moves[1].line, rest);
	EXPECT_TRUE(moves[1].made);

	// [Doruk-Aksoy] Taken over; then the vertex goes and a corner moves in one tic.
	m.Settle();
	taken = m.vertices;
	const std::vector<TakenLine> split = ComputeTakenLines(m);
	EXPECT_TRUE(split[0].live);
	ASSERT_TRUE(m.RemoveVertex(vertex));
	ASSERT_TRUE(m.Move({ Placed{ 1, Point{ -32, 512 } } }));
	moves = ComputeTreeMoves(m, taken, split, { 1 });
	ASSERT_EQ(moves.size(), 3u);
	EXPECT_EQ(moves[0].was.b.y, 256);
	EXPECT_EQ(moves[1].line, 1);
	EXPECT_EQ(moves[1].was.a.x, 0);
	EXPECT_EQ(moves[2].line, rest);
	EXPECT_TRUE(moves[2].gone);

	// [Doruk-Aksoy] A sector's walls reach for one corner, where it is now for a new one and where it was for a removed one.
	m.Settle();
	taken = m.vertices;
	const std::vector<TakenLine> joined = ComputeTakenLines(m);
	const int raft = m.AddSector(ComputePolygon(Point{ 256, 256 }, 64, 3, 0), 0);
	note();
	moves = ComputeTreeMoves(m, taken, joined, {});
	ASSERT_EQ(moves.size(), 3u);
	EXPECT_TRUE(moves[0].made);
	EXPECT_EQ(moves[2].over.at(0).x, 320);
	m.Settle();
	taken = m.vertices;
	const std::vector<TakenLine> rafted = ComputeTakenLines(m);
	ASSERT_TRUE(m.RemoveSector(raft));
	moves = ComputeTreeMoves(m, taken, rafted, {});
	ASSERT_EQ(moves.size(), 3u);
	EXPECT_TRUE(moves[0].gone);
	EXPECT_EQ(moves[0].over.size(), 1u);
}
