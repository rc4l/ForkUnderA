// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/leveledit_compute.h"
#include "features/level-patch/spareslots.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace zx { namespace leveledit {

namespace {

double Cross(const Point &a, const Point &b, const Point &c)
{
	return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

double Distance(const Point &a, const Point &b)
{
	return std::hypot(b.x - a.x, b.y - a.y);
}

bool Same(const Point &a, const Point &b)
{
	return Distance(a, b) <= kTouch;
}

bool OnSegment(const Point &at, const Segment &s)
{
	return levelgeometry::ComputeNearestOnLine(s, at).distance <= kTouch;
}

bool BoxesApart(const Segment &a, const Segment &b)
{
	return std::max(a.a.x, a.b.x) + kTouch < std::min(b.a.x, b.b.x) || std::max(b.a.x, b.b.x) + kTouch < std::min(a.a.x, a.b.x)
		|| std::max(a.a.y, a.b.y) + kTouch < std::min(b.a.y, b.b.y) || std::max(b.a.y, b.b.y) + kTouch < std::min(a.a.y, a.b.y);
}

} // namespace

Point ComputeMoved(const Point &at, const Motion &m)
{
	const double c = std::cos(m.angle), s = std::sin(m.angle);
	const double x = at.x - m.centre.x, y = at.y - m.centre.y;
	return Point{ m.centre.x + x * c - y * s + m.dx, m.centre.y + x * s + y * c + m.dy };
}

Motion ComputeJoined(const Motion &first, const Motion &then)
{
	const Point origin = ComputeMoved(ComputeMoved(Point{ 0, 0 }, first), then);
	return Motion{ origin.x, origin.y, first.angle + then.angle, Point{ 0, 0 } };
}

Motion ComputeUndone(const Motion &m)
{
	const Point origin = ComputeMoved(Point{ 0, 0 }, m), back = ComputeMoved(origin, Motion{ 0, 0, -m.angle, Point{ 0, 0 } });
	return Motion{ -back.x, -back.y, -m.angle, Point{ 0, 0 } };
}

double ComputeSnapped(double units)
{
	return std::floor(units * 65536 + 0.5) / 65536;
}

Point ComputeSnapped(const Point &at)
{
	return Point{ ComputeSnapped(at.x), ComputeSnapped(at.y) };
}

bool ComputeLinesClash(const Segment &a, const Segment &b)
{
	if (BoxesApart(a, b))
		return false;
	const bool aa = Same(a.a, b.a) || Same(a.a, b.b), ab = Same(a.b, b.a) || Same(a.b, b.b);
	if (aa && ab)
		return true;
	if (aa || ab)
	{
		const Point &farA = aa ? a.b : a.a;
		const Point &farB = Same(b.a, aa ? a.a : a.b) ? b.b : b.a;
		return OnSegment(farA, b) || OnSegment(farB, a);
	}
	if (OnSegment(a.a, b) || OnSegment(a.b, b) || OnSegment(b.a, a) || OnSegment(b.b, a))
		return true;
	return (Cross(a.a, a.b, b.a) > 0) != (Cross(a.a, a.b, b.b) > 0) && (Cross(b.a, b.b, a.a) > 0) != (Cross(b.a, b.b, a.b) > 0);
}

bool ComputeInConvex(const Point &at, const std::vector<Point> &outline)
{
	for (size_t i = 0; i < outline.size(); i++)
	{
		if (Cross(outline[i], outline[(i + 1) % outline.size()], at) <= 0)
			return false;
	}
	return !outline.empty();
}

bool ComputeSwept(const Point &at, const Segment &was, const Segment &now)
{
	const auto inTriangle = [&at](const Point &a, const Point &b, const Point &c) {
		return ComputeInConvex(at, { a, b, c }) || ComputeInConvex(at, { a, c, b });
	};
	// [Doruk-Aksoy] The two triangles meet on a diagonal that neither holds, the line itself when only one end moved.
	const bool diagonal = Distance(was.a, now.a) > kTouch && Distance(was.b, now.b) > kTouch;
	return inTriangle(was.a, was.b, now.b) || inTriangle(was.a, now.b, now.a) || (diagonal && OnSegment(at, Segment{ was.a, now.b }));
}

Segment MapModel::SegmentOf(int line) const
{
	return Segment{ vertices[lines[line].v1], vertices[lines[line].v2] };
}

void MapModel::Loaded()
{
	m_loadedVertices = int(vertices.size());
	m_loadedLines = int(lines.size());
	m_loadedSectors = sectorCount;
}

bool MapModel::HasRoom(int moreLines, int moreSectors) const
{
	return moreLines <= m_loadedLines + kSpareLines - int(lines.size()) + int(m_freeLines.size())
		&& moreSectors <= m_loadedSectors + kSpareSectors - sectorCount + int(m_freeSectors.size());
}

bool MapModel::Live(int line) const
{
	return line >= 0 && size_t(line) < lines.size() && !lines[line].loose && !lines[line].gone;
}

// [Doruk-Aksoy] In order, so a script that asks for a vertex's lines one by one gets them alike before and after a save.
void MapModel::File(int line) const
{
	const ModelLine &l = lines[line];
	if (!Live(line))
		return;
	const auto add = [line](std::vector<int> &list) { list.insert(std::lower_bound(list.begin(), list.end(), line), line); };
	m_grid.Put(line, SegmentOf(line));
	add(m_vertexLines[l.v1]);
	if (l.v2 != l.v1)
		add(m_vertexLines[l.v2]);
	const size_t sectors = size_t(std::max(std::max(l.front, l.back) + 1, sectorCount));
	if (m_sectorLines.size() < sectors)
		m_sectorLines.resize(sectors);
	if (l.front >= 0)
		add(m_sectorLines[l.front]);
	if (l.back >= 0 && l.back != l.front)
		add(m_sectorLines[l.back]);
}

void MapModel::Unfile(int line) const
{
	const ModelLine &l = lines[line];
	const auto drop = [line](std::vector<int> &list) { list.erase(std::remove(list.begin(), list.end(), line), list.end()); };
	m_grid.Take(line, SegmentOf(line));
	drop(m_vertexLines[l.v1]);
	drop(m_vertexLines[l.v2]);
	if (l.front >= 0)
		drop(m_sectorLines[l.front]);
	if (l.back >= 0)
		drop(m_sectorLines[l.back]);
}

void MapModel::Refile() const
{
	Box box = { 0, 0, 0, 0 };
	for (size_t i = 0; i < vertices.size(); i++)
	{
		if (i == 0)
			box = ComputeBoxOf(Segment{ vertices[0], vertices[0] });
		ComputeWiden(box, vertices[i]);
	}
	m_grid.Start(ComputeGridOver(box, 128, 256));
	m_vertexLines.assign(vertices.size(), std::vector<int>());
	m_sectorLines.assign(sectorCount, std::vector<int>());
	m_slot.assign(vertices.size(), -1);
	for (size_t i = 0; i < lines.size(); i++)
		File(int(i));
	m_filedLines = lines.size();
}

void MapModel::FileOnce() const
{
	if (m_filedLines != lines.size() || m_vertexLines.size() != vertices.size())
		Refile();
}

const std::vector<int> &MapModel::LinesAtVertex(int vertex) const
{
	static const std::vector<int> none;
	FileOnce();
	return vertex >= 0 && size_t(vertex) < m_vertexLines.size() ? m_vertexLines[vertex] : none;
}

const std::vector<int> &MapModel::LinesOfSector(int sector) const
{
	static const std::vector<int> none;
	FileOnce();
	return sector >= 0 && size_t(sector) < m_sectorLines.size() ? m_sectorLines[sector] : none;
}

std::vector<int> MapModel::LinesNear(const Box &box) const
{
	FileOnce();
	return m_grid.Near(box);
}

bool MapModel::Movable(int vertex) const
{
	return !LinesAtVertex(vertex).empty();
}

int MapModel::VertexLine(int vertex, int i) const
{
	const std::vector<int> &at = LinesAtVertex(vertex);
	return i >= 0 && size_t(i) < at.size() ? at[i] : -1;
}

std::vector<int> MapModel::SectorVertices(int sector) const
{
	std::vector<int> found;
	for (int line : LinesOfSector(sector))
	{
		found.push_back(lines[line].v1);
		found.push_back(lines[line].v2);
	}
	std::sort(found.begin(), found.end());
	found.erase(std::unique(found.begin(), found.end()), found.end());
	return found;
}

std::vector<int> MapModel::SectorsWithin(int sector) const
{
	std::vector<int> found = { sector }, left = LinesOfSector(sector);
	const auto has = [](const std::vector<int> &list, int what) { return std::find(list.begin(), list.end(), what) != list.end(); };
	const auto across = [this](int line, int from) { return lines[line].front == from ? lines[line].back : lines[line].front; };
	while (!left.empty())
	{
		// [Doruk-Aksoy] The walls that hang together with one: with the sector outside them they bound a hole in it, whatever fills that being inside the sector.
		std::vector<int> ring = { left.back() };
		left.pop_back();
		double area = 0, west = 1e9, east = -1e9, south = 1e9, north = -1e9;
		for (size_t i = 0; i < ring.size(); i++)
		{
			const ModelLine l = lines[ring[i]];
			const Point &a = vertices[l.v1], &b = vertices[l.v2];
			area += (int(l.back == sector) - int(l.front == sector)) * (a.x * b.y - a.y * b.x);
			west = std::min({ west, a.x, b.x });
			east = std::max({ east, a.x, b.x });
			south = std::min({ south, a.y, b.y });
			north = std::max({ north, a.y, b.y });
			const auto apart = [this, &l](int line) {
				const ModelLine &o = lines[line];
				return o.v1 != l.v1 && o.v1 != l.v2 && o.v2 != l.v1 && o.v2 != l.v2;
			};
			const auto meeting = std::stable_partition(left.begin(), left.end(), apart);
			ring.insert(ring.end(), meeting, left.end());
			left.erase(meeting, left.end());
		}
		for (size_t w = 0; w < ring.size() && area < 0; w++)
		{
			std::vector<int> part = { across(ring[w], sector) };
			if (part[0] < 0 || has(found, part[0]))
				continue;
			// [Doruk-Aksoy] What reaches past the hole is not in it, as where a map's lines don't close.
			bool inside = true;
			for (size_t i = 0; i < part.size() && inside; i++)
			{
				for (int line : LinesOfSector(part[i]))
				{
					const Segment at = SegmentOf(line);
					inside = inside && std::min(at.a.x, at.b.x) >= west && std::max(at.a.x, at.b.x) <= east && std::min(at.a.y, at.b.y) >= south && std::max(at.a.y, at.b.y) <= north;
					const int next = across(line, part[i]);
					if (next >= 0 && next != sector && !has(part, next))
						part.push_back(next);
				}
			}
			if (inside)
				found.insert(found.end(), part.begin(), part.end());
		}
	}
	return found;
}

std::vector<int> MapModel::SectorsRound(const std::vector<int> &group) const
{
	std::set<int> found;
	for (int sector : group)
	{
		for (int line : LinesOfSector(sector))
			found.insert({ lines[line].front, lines[line].back });
	}
	found.erase(-1);
	for (int sector : group)
		found.erase(sector);
	return std::vector<int>(found.begin(), found.end());
}

std::vector<FollowingFloor> MapModel::FloorsFollowing(const std::vector<int> &group) const
{
	const auto moves = [&group](int sector) { return std::find(group.begin(), group.end(), sector) != group.end(); };
	const auto shows = [&](int sector, int control) { return moves(sector) && FloorAt(sector, control) >= 0; };
	std::vector<FollowingFloor> found;
	for (const ModelFloor &f : floors)
	{
		if (f.gone || !moves(f.sector))
			continue;
		bool follows = true, sole = true;
		for (const ModelFloor &other : floors)
		{
			if (other.gone || other.control != f.control || moves(other.sector))
				continue;
			sole = false;
			for (int line : LinesOfSector(other.sector))
				follows = follows && !shows(lines[line].front, f.control) && !shows(lines[line].back, f.control);
		}
		if (follows)
			found.push_back(FollowingFloor{ f.sector, f.control, sole });
	}
	return found;
}

int MapModel::FloorBeside(int sector, int control) const
{
	for (int line : LinesOfSector(sector))
	{
		for (int other : { lines[line].front, lines[line].back })
		{
			if (other >= 0 && other != sector && FloorAt(other, control) >= 0)
				return other;
		}
	}
	return -1;
}

std::vector<int> MapModel::LinesOf(const std::vector<Placed> &moves) const
{
	std::vector<int> movers;
	for (const Placed &m : moves)
		movers.insert(movers.end(), m_vertexLines[m.vertex].begin(), m_vertexLines[m.vertex].end());
	std::sort(movers.begin(), movers.end());
	movers.erase(std::unique(movers.begin(), movers.end()), movers.end());
	return movers;
}

bool MapModel::Fits(const std::vector<Placed> &moves) const
{
	FileOnce();
	return Fits(moves, LinesOf(moves));
}

bool MapModel::Fits(const std::vector<Placed> &moves, const std::vector<int> &movers) const
{
	for (size_t i = 0; i < moves.size(); i++)
		m_slot[moves[i].vertex] = int(i);
	const auto moved = [this](int vertex) { return m_slot[vertex] >= 0; };
	const auto after = [this, &moves](int vertex) { return m_slot[vertex] >= 0 ? moves[m_slot[vertex]].to : vertices[vertex]; };
	// [Doruk-Aksoy] How far any of them goes, since the grid files a line that moves where it was.
	double farthest = 0;
	for (const Placed &m : moves)
		farthest = std::max(farthest, Distance(vertices[m.vertex], m.to));
	bool fits = true;
	for (size_t i = 0; i < movers.size() && fits; i++)
		fits = LineFits(movers[i], moved, after, farthest);
	for (const Placed &m : moves)
		m_slot[m.vertex] = -1;
	return fits;
}

template <class Moved, class After>
bool MapModel::LineFits(int t, const Moved &moved, const After &after, double farthest) const
{
	const ModelLine &l = lines[t];
	const Segment was = SegmentOf(t), now = { after(l.v1), after(l.v2) };
	if (Distance(now.a, now.b) < kShortestLine)
		return false;
	const double left = std::min(std::min(was.a.x, was.b.x), std::min(now.a.x, now.b.x)), right = std::max(std::max(was.a.x, was.b.x), std::max(now.a.x, now.b.x));
	const double low = std::min(std::min(was.a.y, was.b.y), std::min(now.a.y, now.b.y)), high = std::max(std::max(was.a.y, was.b.y), std::max(now.a.y, now.b.y));
	const Segment paths[] = { Segment{ was.a, now.a }, Segment{ was.b, now.b } };
	for (int o : m_grid.Near(Box{ left - farthest, right + farthest, low - farthest, high + farthest }))
	{
		const ModelLine &other = lines[o];
		if (o == t)
			continue;
		const Segment otherNow = { after(other.v1), after(other.v2) };
		if (std::max(otherNow.a.x, otherNow.b.x) < left - kTouch || std::min(otherNow.a.x, otherNow.b.x) > right + kTouch
			|| std::max(otherNow.a.y, otherNow.b.y) < low - kTouch || std::min(otherNow.a.y, otherNow.b.y) > high + kTouch)
			continue;
		const Segment otherWas = SegmentOf(o);
		if (ComputeLinesClash(now, otherNow) && !ComputeLinesClash(was, otherWas))
			return false;
		if (moved(other.v1) || moved(other.v2))
			continue;
		// [Doruk-Aksoy] A line that stays may be jumped over whole: an end's path crosses it, or it lies in what the wall swept.
		for (int end = 0; end < 2; end++)
		{
			const int vertex = end == 0 ? l.v1 : l.v2;
			if (vertex != other.v1 && vertex != other.v2 && moved(vertex) && ComputeLinesClash(paths[end], otherWas))
				return false;
		}
		const int ends[] = { other.v1, other.v2 };
		for (int vertex : ends)
		{
			const Point &at = vertices[vertex];
			if (vertex != l.v1 && vertex != l.v2 && ComputeSwept(at, was, now))
				return false;
		}
	}
	return true;
}

void MapModel::Put(const std::vector<Placed> &moves, const std::vector<int> &movers)
{
	for (int line : movers)
		m_grid.Take(line, SegmentOf(line));
	for (const Placed &m : moves)
		vertices[m.vertex] = m.to;
	for (int line : movers)
		m_grid.Put(line, SegmentOf(line));
}

bool MapModel::Move(const std::vector<Placed> &moves)
{
	FileOnce();
	const std::vector<int> movers = LinesOf(moves);
	if (!Fits(moves, movers))
		return false;
	Put(moves, movers);
	return true;
}

std::vector<int> MapModel::MoveWhole(const std::vector<int> &sectors, const Motion &motion)
{
	FileOnce();
	std::vector<int> corners;
	for (int s : sectors)
	{
		for (int line : LinesOfSector(s))
		{
			corners.push_back(lines[line].v1);
			corners.push_back(lines[line].v2);
		}
	}
	std::sort(corners.begin(), corners.end());
	corners.erase(std::unique(corners.begin(), corners.end()), corners.end());
	m_exact.resize(vertices.size(), Point{ 0, 0 });
	std::vector<Placed> moves;
	std::vector<Point> exact;
	for (int v : corners)
	{
		// [Doruk-Aksoy] One that something else has moved since is really where it is.
		const Point was = ComputeSnapped(m_exact[v]);
		exact.push_back(ComputeMoved(was.x == vertices[v].x && was.y == vertices[v].y ? m_exact[v] : vertices[v], motion));
		moves.push_back(Placed{ v, ComputeSnapped(exact.back()) });
	}
	const std::vector<int> movers = LinesOf(moves);
	std::vector<int> outer;
	const auto within = [&sectors](int sector) { return std::binary_search(sectors.begin(), sectors.end(), sector); };
	for (int line : movers)
	{
		if (!within(lines[line].front) || !within(lines[line].back))
			outer.push_back(line);
	}
	if (moves.empty() || !Fits(moves, outer))
		return {};
	Put(moves, movers);
	for (size_t i = 0; i < corners.size(); i++)
		m_exact[corners[i]] = exact[i];
	return corners;
}

int MapModel::Split(int line, double fraction)
{
	const Segment s = SegmentOf(line);
	return SplitAt(line, ComputeSnapped(Point{ s.a.x + (s.b.x - s.a.x) * fraction, s.a.y + (s.b.y - s.a.y) * fraction }));
}

int MapModel::SplitAt(int line, const Point &at)
{
	const Segment s = SegmentOf(line);
	const double before = Distance(s.a, at), after = Distance(at, s.b);
	if (!Live(line) || !HasRoom(1, 0) || before < kShortestLine || after < kShortestLine)
		return -1;
	FileOnce();
	Change c = {};
	c.kind = Change::kSplit;
	c.line = line;
	c.before = before;
	c.after = after;
	const int vertex = TakeVertex(at);
	ModelLine rest = lines[line];
	rest.like = line < m_loadedLines ? line : rest.like;
	rest.rest = true;
	rest.v1 = vertex;
	Unfile(line);
	lines[line].v2 = vertex;
	File(line);
	c.vertices.push_back(vertex);
	c.lines.push_back(TakeLine(rest));
	changes.push_back(c);
	return vertex;
}

int MapModel::TakeVertex(const Point &at)
{
	if (!m_freeVertices.empty())
	{
		const int vertex = m_freeVertices.back();
		m_freeVertices.pop_back();
		vertices[vertex] = at;
		return vertex;
	}
	vertices.push_back(at);
	m_vertexLines.resize(vertices.size());
	m_slot.resize(vertices.size(), -1);
	return int(vertices.size()) - 1;
}

int MapModel::TakeLine(const ModelLine &line)
{
	int at = int(lines.size());
	if (m_freeLines.empty())
		lines.push_back(line);
	else
	{
		at = m_freeLines.back();
		m_freeLines.pop_back();
		lines[at] = line;
	}
	m_filedLines = lines.size();
	File(at);
	return at;
}

bool MapModel::RemoveVertex(int vertex)
{
	const std::vector<int> at = LinesAtVertex(vertex);
	if (at.size() != 2)
		return false;
	const int rest = lines[at[0]].rest && lines[at[0]].v1 == vertex ? at[0] : at[1], first = rest == at[0] ? at[1] : at[0];
	if (!lines[rest].rest || lines[rest].v1 != vertex)
		return false;
	const Point a = vertices[lines[first].v1], b = vertices[lines[rest].v2];
	const double length = Distance(a, b), before = Distance(a, vertices[vertex]), after = Distance(vertices[vertex], b);
	if (length < 2 * kShortestLine)
		return false;
	// [Doruk-Aksoy] The line fits when its vertex could go to where it lies on the straight way.
	const double margin = kShortestLine / length;
	const double part = std::min(std::max(before / (before + after), margin), 1 - margin);
	if (!Fits({ Placed{ vertex, Point{ a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part } } }))
		return false;
	Unfile(first);
	Unfile(rest);
	lines[rest].gone = true;
	lines[first].v2 = lines[rest].v2;
	File(first);
	Change c = {};
	c.kind = Change::kJoin;
	c.line = first;
	c.lines.push_back(rest);
	c.vertices.push_back(vertex);
	changes.push_back(c);
	return true;
}

void MapModel::DropFloors(int sector)
{
	for (int i = int(floors.size()); i-- > 0;)
	{
		if (!floors[i].gone && (floors[i].sector == sector || floors[i].control == sector))
			DropFloor(i);
	}
}

// [Doruk-Aksoy] Makes the ground a pit was dug into whole again, its walls against anything else the ground's.
void MapModel::Fill(int pit, const std::vector<int> &walls)
{
	Change c = {};
	c.kind = Change::kDig;
	c.line = walls[0];
	c.sector = -1;
	c.parent = pits.at(pit).ground;
	c.lines = walls;
	c.dropped.push_back(pit);
	for (int line : walls)
	{
		ModelLine &l = lines[line];
		Unfile(line);
		l.front = l.front == pit ? c.parent : l.front;
		l.back = l.back == pit ? c.parent : l.back;
		// [Doruk-Aksoy] One of the map's own stays, whatever is beside it.
		l.gone = l.front == l.back && line >= m_loadedLines && l.like < 0;
		File(line);
		c.sides.push_back(Change::Sides{ line, l.front, l.back, false, l.gone });
	}
	added[pit - m_loadedSectors].gone = true;
	pits.erase(pit);
	changes.push_back(c);
}

bool MapModel::RemoveSector(int sector)
{
	const std::vector<int> walls = LinesOfSector(sector);
	if (sector < m_loadedSectors || walls.empty())
		return false;
	if (pits.count(sector) != 0)
	{
		if (std::any_of(walls.begin(), walls.end(), [&](int line) { return lines[line].front == sector && lines[line].back >= m_loadedSectors && pits.count(lines[line].back) == 0; }))
			return false;
		DropFloors(sector);
		Fill(sector, walls);
		return true;
	}
	const bool outside = added[sector - m_loadedSectors].outside;
	for (int line : walls)
	{
		if ((outside ? lines[line].front : lines[line].back) != sector || (outside && lines[line].back >= 0))
			return false;
	}
	DropFloors(sector);
	Change c = {};
	c.kind = Change::kRemove;
	c.sector = sector;
	c.parent = outside ? -1 : lines[walls[0]].front;
	c.lines = walls;
	c.vertices = SectorVertices(sector);
	for (int line : walls)
	{
		Unfile(line);
		lines[line].gone = true;
	}
	added[sector - m_loadedSectors].gone = true;
	changes.push_back(c);
	return true;
}

std::vector<int> ComputeMadeVertices(const std::vector<Change> &changes, size_t from)
{
	std::vector<int> made;
	for (size_t i = from; i < changes.size(); i++)
	{
		const Change &c = changes[i];
		if (c.kind == Change::kSplit || c.kind == Change::kSector || c.kind == Change::kDig)
			made.insert(made.end(), c.vertices.begin(), c.vertices.end());
	}
	return made;
}

void MapModel::Settle()
{
	FileOnce();
	changes.clear();
	m_freeVertices.clear();
	m_freeLines.clear();
	m_freeSectors.clear();
	for (int v = int(vertices.size()); v-- > m_loadedVertices;)
	{
		if (m_vertexLines[v].empty())
			m_freeVertices.push_back(v);
	}
	for (int l = int(lines.size()); l-- > m_loadedLines;)
	{
		if (lines[l].gone)
			m_freeLines.push_back(l);
	}
	for (int s = sectorCount; s-- > m_loadedSectors;)
	{
		if (added[s - m_loadedSectors].gone)
			m_freeSectors.push_back(s);
	}
}

int MapModel::SectorAt(const Point &at, int *line) const
{
	FileOnce();
	double nearest = 0;
	int found = -1;
	const GridShape &grid = m_grid.Shape();
	const int row = m_grid.Row(at.y);
	// [Doruk-Aksoy] Cell by cell eastwards, until the nearest line found lies before the next.
	for (int col = m_grid.Column(at.x); col < grid.cols && (found < 0 || nearest >= grid.x + col * grid.size); col++)
	{
		for (int i : m_grid.Cell(col, row))
		{
			const ModelLine &l = lines[i];
			const Segment s = SegmentOf(i);
			if (l.front == l.back || (s.a.y > at.y) == (s.b.y > at.y))
				continue;
			const double x = s.a.x + (s.b.x - s.a.x) * (at.y - s.a.y) / (s.b.y - s.a.y);
			if (x >= at.x && (found < 0 || x < nearest))
			{
				nearest = x;
				found = i;
			}
		}
	}
	if (line != nullptr)
		*line = found;
	if (found < 0)
		return -1;
	// [Doruk-Aksoy] A line going north has its front, on its right, to the east.
	const Segment s = SegmentOf(found);
	return s.b.y > s.a.y ? lines[found].back : lines[found].front;
}

// [Doruk-Aksoy] The wall least far from a point, whichever way, of those wanted.
int MapModel::NearestLine(const Point &at, const std::function<bool(int)> &wanted) const
{
	int nearest = -1;
	double least = 0;
	for (size_t i = 0; i < lines.size(); i++)
	{
		if (!Live(int(i)) || (wanted && !wanted(int(i))))
			continue;
		const double off = Distance(at, levelgeometry::ComputeNearestOnLine(SegmentOf(int(i)), at).at);
		if (nearest >= 0 && off >= least)
			continue;
		nearest = int(i);
		least = off;
	}
	return nearest;
}

int MapModel::AddSector(const std::vector<Point> &corners, int tag)
{
	Point middle = { 0, 0 };
	for (const Point &c : corners)
	{
		middle.x += c.x / corners.size();
		middle.y += c.y / corners.size();
	}
	int line = -1;
	const int parent = SectorAt(middle, &line);
	if (parent < 0)
		line = NearestLine(middle);
	if (corners.size() < 3 || line < 0 || !HasRoom(int(corners.size()), 1))
		return -1;
	Box box = ComputeBoxOf(Segment{ middle, middle });
	for (size_t i = 0; i < corners.size(); i++)
	{
		const Segment edge = { corners[i], corners[(i + 1) % corners.size()] };
		if (Distance(edge.a, edge.b) < kShortestLine || std::fabs(edge.a.x) > kFarthest || std::fabs(edge.a.y) > kFarthest)
			return -1;
		ComputeWiden(box, corners[i]);
		for (int l : m_grid.Near(ComputeBoxOf(edge)))
		{
			if (ComputeLinesClash(edge, SegmentOf(l)))
				return -1;
		}
	}
	for (int l : m_grid.Near(box))
	{
		if (ComputeInConvex(vertices[lines[l].v1], corners))
			return -1;
	}
	const int beside = parent < 0 ? lines[line].front : parent;
	const ModelSector made = { beside < m_loadedSectors ? beside : added[beside - m_loadedSectors].like, tag, false, parent < 0 };
	Change c = {};
	c.kind = Change::kSector;
	c.line = line;
	c.parent = parent;
	c.tag = tag;
	c.sector = TakeSector(made);
	for (const Point &corner : corners)
		c.vertices.push_back(TakeVertex(corner));
	// [Doruk-Aksoy] Walked counterclockwise, the sector round it is on each line's right, its front; in the void the walls run the other way and the new one is in front.
	for (size_t i = 0; i < corners.size(); i++)
	{
		const int from = c.vertices[i], to = c.vertices[(i + 1) % corners.size()];
		c.lines.push_back(TakeLine(parent < 0 ? ModelLine{ to, from, c.sector, -1, false } : ModelLine{ from, to, parent, c.sector, false }));
	}
	changes.push_back(c);
	if (parent >= 0)
		CopyFloors(parent, c.sector);
	return c.sector;
}

int MapModel::TakeSector(const ModelSector &sector)
{
	if (m_freeSectors.empty())
	{
		added.push_back(sector);
		return sectorCount++;
	}
	const int at = m_freeSectors.back();
	m_freeSectors.pop_back();
	added[at - m_loadedSectors] = sector;
	return at;
}

void MapModel::CopyFloors(int from, int to)
{
	for (size_t i = 0, had = floors.size(); i < had; i++)
	{
		if (floors[i].sector != from || floors[i].gone)
			continue;
		ModelFloor same = floors[i];
		same.sector = to;
		same.loaded = false;
		floors.push_back(same);
		Change shown = {};
		shown.kind = Change::kFloor;
		shown.floor = same;
		changes.push_back(shown);
	}
}

bool MapModel::HasSector(int sector) const
{
	return sector >= 0 && sector < sectorCount && (sector < m_loadedSectors || !added[sector - m_loadedSectors].gone);
}

int MapModel::FloorAt(int sector, int control) const
{
	for (size_t i = 0; i < floors.size(); i++)
	{
		if (floors[i].sector == sector && floors[i].control == control && !floors[i].gone)
			return int(i);
	}
	return -1;
}

void MapModel::DropFloor(int at)
{
	Change c = {};
	c.kind = Change::kDropFloor;
	c.floor = floors[at];
	changes.push_back(c);
	if (floors[at].loaded)
		floors[at].gone = true;
	else
		floors.erase(floors.begin() + at);
}

bool MapModel::AddFloor(int sector, int control, int flags, int alpha)
{
	if (!HasSector(sector) || !HasSector(control) || sector == control || FloorAt(sector, control) >= 0)
		return false;
	const std::vector<int> &walls = LinesOfSector(control);
	if (walls.empty())
		return false;
	// [Doruk-Aksoy] One that stays as long as the sector does, which what a split left may not.
	const auto lasting = std::find_if(walls.begin(), walls.end(), [this](int line) { return !lines[line].rest; });
	Change c = {};
	c.kind = Change::kFloor;
	c.floor = ModelFloor{ sector, control, flags, alpha, lasting != walls.end() ? *lasting : walls[0], false, false };
	floors.push_back(c.floor);
	changes.push_back(c);
	return true;
}

bool MapModel::RemoveFloor(int sector, int control)
{
	const int at = FloorAt(sector, control);
	if (at >= 0)
		DropFloor(at);
	return at >= 0;
}

bool ComputeIndexes(int index, int count)
{
	return index >= 0 && index < count;
}

bool ComputeSavedSound(const MapModel &m)
{
	const int vertices = int(m.vertices.size()), lines = int(m.lines.size());
	const auto maybe = [](int index, int count) { return index == -1 || ComputeIndexes(index, count); };
	const auto sector = [&m](const ModelSector &s) { return ComputeIndexes(s.like, m.LoadedSectors()); };
	const auto line = [&](const ModelLine &l) {
		return ComputeIndexes(l.v1, vertices) && ComputeIndexes(l.v2, vertices) && maybe(l.front, m.sectorCount) && maybe(l.back, m.sectorCount) && maybe(l.like, m.LoadedLines());
	};
	// [Doruk-Aksoy] A wall copied from none is made anew.
	const auto wall = [](const ModelLine &l) { return l.like >= 0 || l.front >= 0; };
	const auto pit = [&m](const std::pair<const int, Pit> &p) { return p.first >= m.LoadedSectors() && p.first < m.sectorCount && ComputeIndexes(p.second.ground, m.sectorCount); };
	const auto floor = [&](const ModelFloor &f) {
		return f.loaded || (ComputeIndexes(f.sector, m.sectorCount) && ComputeIndexes(f.control, m.sectorCount) && ComputeIndexes(f.master, lines));
	};
	return std::all_of(m.added.begin(), m.added.end(), sector) && std::all_of(m.lines.begin(), m.lines.end(), line)
		&& std::all_of(m.lines.begin() + m.LoadedLines(), m.lines.end(), wall) && std::all_of(m.floors.begin(), m.floors.end(), floor)
		&& std::all_of(m.pits.begin(), m.pits.end(), pit);
}

std::vector<Point> ComputePolygon(const Point &centre, double radius, int corners, double angle)
{
	std::vector<Point> points;
	for (int i = 0; i < corners; i++)
	{
		const double at = angle + 2 * 3.14159265358979323846 * i / corners;
		points.push_back(ComputeSnapped(Point{ centre.x + radius * std::cos(at), centre.y + radius * std::sin(at) }));
	}
	return points;
}

FlatPlace ComputeFollowedFlat(const FlatPlace &flat, const Motion &m)
{
	// [Doruk-Aksoy] A texel is (x, -y) turned by the plane's angle, then moved by its offsets, so the angle goes against the turn.
	const auto turned = [](const Point &p, double angle) {
		const double c = std::cos(-angle), s = std::sin(-angle);
		return Point{ p.x * c + p.y * s, p.x * s - p.y * c };
	};
	const double angle = flat.angle - m.angle;
	const Point was = turned(m.centre, flat.angle), now = turned(ComputeMoved(m.centre, m), angle);
	return FlatPlace{ flat.x + was.x - now.x, flat.y + was.y - now.y, angle };
}

bool ComputeGoesOn(const FlatLook &flat, const std::vector<FlatLook> &around)
{
	return !around.empty() && std::all_of(around.begin(), around.end(), [&flat](const FlatLook &other) { return other == flat; });
}

Slope ComputeFollowedSlope(const Slope &slope, const Motion &m, const Point &at)
{
	const double c = std::cos(m.angle), s = std::sin(m.angle);
	const double a = ComputeSnapped(slope.a * c - slope.b * s), b = ComputeSnapped(slope.a * s + slope.b * c);
	const Point from = ComputeMoved(at, ComputeUndone(m));
	return Slope{ a, b, ComputeSnapped(slope.a * from.x + slope.b * from.y + slope.d - a * at.x - b * at.y) };
}

std::vector<Point> ComputePushSpots(const Point &at, const Point &push, double radius)
{
	std::vector<Point> spots;
	const double length = std::hypot(push.x, push.y);
	const double reach = length + 2 * radius;
	if (length > 0)
	{
		for (double d = length; d < reach + 4; d += 4)
			spots.push_back(Point{ at.x + push.x / length * d, at.y + push.y / length * d });
	}
	for (double d = 4; d < reach + 4; d += 4)
	{
		for (int i = 0; i < 8; i++)
			spots.push_back(Point{ at.x + d * std::cos(i * 0.78539816339744831), at.y + d * std::sin(i * 0.78539816339744831) });
	}
	return spots;
}

std::vector<Point> ComputeNudges(const Point &at)
{
	std::vector<Point> spots;
	for (double d = 0.125; d <= 8; d *= 2)
	{
		for (int i = 0; i < 8; i++)
			spots.push_back(Point{ at.x + d * std::cos(i * 0.78539816339744831), at.y + d * std::sin(i * 0.78539816339744831) });
	}
	return spots;
}

bool ComputeCallsAny(const unsigned char *data, size_t size, int pcode, int first, int last)
{
	const auto word = [data](size_t at) { return data[at] | data[at + 1] << 8; };
	for (size_t i = 0; i + 5 <= size; i++)
	{
		// [Doruk-Aksoy] Compact: a code from 240 up in two bytes, a byte of arguments, two of function; the long form gives each four.
		const bool compact = data[i] == 240 + ((pcode - 240) >> 8) && data[i + 1] == ((pcode - 240) & 255);
		const bool wide = i + 12 <= size && word(i) == pcode && word(i + 2) == 0 && word(i + 10) == 0;
		const int called = compact ? word(i + 3) : wide ? word(i + 8) : first - 1;
		if (called >= first && called <= last)
			return true;
	}
	return false;
}

std::vector<int> ComputeOwnVertices(const int *oldToNew, int oldCount, int newCount)
{
	std::vector<int> own(newCount, -1);
	for (int i = oldCount - 1; i >= 0; i--)
	{
		if (oldToNew[i] >= 0)
			own[oldToNew[i]] = i;
	}
	return own;
}

}} // namespace zx::leveledit
