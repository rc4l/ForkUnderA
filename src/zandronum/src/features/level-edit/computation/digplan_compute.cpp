// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/digplan_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace zx { namespace leveledit {

namespace {

// [Doruk-Aksoy] How far a blast's walls stay from any corner, how short a cut may leave a line, and how often a blast is turned a little until both hold.
const double kClear = 0.5;
const double kShortestPiece = 1.01;
const int kTries = 48;
const int kDigFallIn = kDigCrumble | kDigNoIslands;

// [Doruk-Aksoy] How far beside a line its side is looked at, less than any corner is from another line.
const double kBeside = 1.0 / 64;

double Length(const Segment &s)
{
	return std::hypot(s.b.x - s.a.x, s.b.y - s.a.y);
}

Point Along(const Segment &s, double part)
{
	return Point{ s.a.x + (s.b.x - s.a.x) * part, s.a.y + (s.b.y - s.a.y) * part };
}

Point Beside(const Segment &s, bool left)
{
	const double by = (left ? kBeside : -kBeside) / Length(s);
	const Point middle = Along(s, 0.5);
	return Point{ middle.x - (s.b.y - s.a.y) * by, middle.y + (s.b.x - s.a.x) * by };
}

double Twice(const Segment &s)
{
	return s.a.x * s.b.y - s.a.y * s.b.x;
}

bool Near(const Point &at, const Segment &s)
{
	return levelgeometry::ComputeNearestOnLine(s, at).distance < kClear;
}

// [Doruk-Aksoy] How far along `a` the other crosses it, or -1.
double CrossingOf(const Segment &a, const Segment &b)
{
	const double ax = a.b.x - a.a.x, ay = a.b.y - a.a.y, bx = b.b.x - b.a.x, by = b.b.y - b.a.y;
	const double across = ax * by - ay * bx;
	if (across == 0)
		return -1;
	const double u = ((b.a.x - a.a.x) * by - (b.a.y - a.a.y) * bx) / across;
	const double v = ((b.a.x - a.a.x) * ay - (b.a.y - a.a.y) * ax) / across;
	return u > 0 && u < 1 && v > 0 && v < 1 ? u : -1;
}

typedef std::pair<double, double> Key;
Key KeyOf(const Point &at)
{
	return Key(at.x, at.y);
}

// [Doruk-Aksoy] A line's or the blast's own edge between two cuts, with the sectors on its right and left as they are.
struct Piece
{
	Segment at;
	int line;            // [Doruk-Aksoy] -1 for the blast's
	int right, left;
	int front = 0, back = 0;
	bool blastRight = false, blastLeft = false;
};

// [Doruk-Aksoy] The cuts of an edge in order, each a part of its length and the place, which both lines there share.
typedef std::vector<std::pair<double, Point>> Cuts;

// [Doruk-Aksoy] What lies between an edge's cuts, none when one would be too short.
std::vector<Segment> Between(const Segment &s, Cuts &cuts)
{
	std::sort(cuts.begin(), cuts.end(), [](const std::pair<double, Point> &a, const std::pair<double, Point> &b) { return a.first < b.first; });
	std::vector<Segment> parts;
	Point from = s.a;
	for (const std::pair<double, Point> &c : cuts)
	{
		parts.push_back(Segment{ from, c.second });
		from = c.second;
	}
	parts.push_back(Segment{ from, s.b });
	for (const Segment &p : parts)
	{
		if (!cuts.empty() && Length(p) < kShortestPiece)
			return std::vector<Segment>();
	}
	return parts;
}

struct Loop
{
	std::vector<Segment> edges;
	double area;
};

class Digger
{
public:
	Digger(const MapModel &model, const Blast &blast, const std::vector<Point> &corners)
		: m(model), m_blast(blast), m_corners(corners)
	{
		for (size_t i = 0; i < corners.size(); i++)
			m_outline.push_back(Segment{ corners[i], corners[(i + 1) % corners.size()] });
	}

	// [Doruk-Aksoy] False when this outline comes too near a corner, so another may still do.
	bool Cut();
	DigPlan Plan();

private:
	bool IsPit(int sector) const;
	bool IsGround(int sector) const { return sector == m_ground && m_blast.only.empty(); }
	bool MayDig(int sector) const { return IsGround(sector) || IsPit(sector); }
	const Loop *RoomOf(const Point &at) const;
	bool Blown(const Point &at) const;
	bool Reaches();
	void FindTouched();
	double DistanceTo(int pit) const;
	void ChooseJoined();
	int After(int sector, bool blown);
	int NewLabel(int like, bool blast);
	void Label();
	void DropIslands();
	double BlastArea() const;
	void Report(DigPlan &plan) const;

	const MapModel &m;
	const Blast &m_blast;
	const std::vector<Point> &m_corners;
	std::vector<Segment> m_outline;
	int m_ground = -1;
	std::map<int, Cuts> m_cuts;
	std::vector<Piece> m_pieces;
	std::vector<Loop> m_rooms;       // [Doruk-Aksoy] what walls part the blast's inside into, empty when none do
	std::vector<int> m_touched;      // [Doruk-Aksoy] the pits the blast reaches, the one begun first at the front
	std::map<int, int> m_labels;     // [Doruk-Aksoy] of the blown part of each sector
	std::vector<DigRegion> m_new;
};

bool Digger::IsPit(int sector) const
{
	if (!m_blast.only.empty() && std::find(m_blast.only.begin(), m_blast.only.end(), sector) == m_blast.only.end())
		return false;
	const std::map<int, Pit>::const_iterator it = m.pits.find(sector);
	return it != m.pits.end() && it->second.ground == m_ground && ((m_blast.flags & kDigSameTag) == 0 || m.added[sector - m.LoadedSectors()].tag == m_blast.tag);
}

bool Digger::Cut()
{
	const int in = m.SectorAt(m_blast.centre);
	const std::map<int, Pit>::const_iterator pit = m.pits.find(in);
	m_ground = pit != m.pits.end() ? pit->second.ground : in;

	Box box = ComputeBoxOf(Segment{ m_corners[0], m_corners[1] });
	for (const Point &c : m_corners)
		ComputeWiden(box, c);
	std::vector<Cuts> own(m_corners.size());
	std::set<int> lines, sectors = { in };
	for (int l : m.LinesNear(box))
	{
		const Segment s = m.SegmentOf(l);
		lines.insert(l);
		sectors.insert(m.lines[l].front);
		sectors.insert(m.lines[l].back);
		for (size_t i = 0; i < m_corners.size(); i++)
		{
			const Segment &edge = m_outline[i];
			if (Near(s.a, edge) || Near(s.b, edge) || Near(edge.a, s))
				return false;
			const double part = CrossingOf(s, edge);
			if (part < 0)
				continue;
			const Point at = ComputeSnapped(Along(s, part));
			m_cuts[l].push_back(std::make_pair(part, at));
			own[i].push_back(std::make_pair(CrossingOf(edge, s), at));
		}
	}
	// [Doruk-Aksoy] Whether ground is shut in is up to every pit round it, near or not.
	for (const std::pair<const int, Pit> &p : (m_blast.flags & kDigFallIn) != 0 ? m.pits : std::map<int, Pit>())
		sectors.insert(p.first);
	for (int s : sectors)
	{
		if (IsPit(s))
			lines.insert(m.LinesOfSector(s).begin(), m.LinesOfSector(s).end());
	}
	for (int l : lines)
	{
		const std::vector<Segment> parts = Between(m.SegmentOf(l), m_cuts[l]);
		if (parts.empty())
			return false;
		for (const Segment &part : parts)
			m_pieces.push_back(Piece{ part, l, m.lines[l].front, m.lines[l].back });
	}
	for (size_t i = 0; i < m_corners.size(); i++)
	{
		const std::vector<Segment> parts = Between(m_outline[i], own[i]);
		if (parts.empty())
			return false;
		for (const Segment &p : parts)
		{
			if (Length(p) < kShortestPiece)
				return false;
			const int sector = m.SectorAt(Along(p, 0.5));
			m_pieces.push_back(Piece{ p, -1, sector, sector });
		}
	}
	return true;
}

// [Doruk-Aksoy] The smallest of the rooms round a point.
const Loop *Digger::RoomOf(const Point &at) const
{
	const Loop *found = nullptr;
	for (const Loop &room : m_rooms)
	{
		if ((found == nullptr || room.area < found->area) && levelgeometry::ComputeInsideLoops(room.edges, at))
			found = &room;
	}
	return found;
}

bool Digger::Blown(const Point &at) const
{
	return levelgeometry::ComputeInsideLoops(m_outline, at) && (m_rooms.empty() || RoomOf(at) == RoomOf(m_blast.centre));
}

// [Doruk-Aksoy] False when something the blast can't dig is in its way and it isn't to stop there; the walls it stops at part it into rooms.
bool Digger::Reaches()
{
	std::vector<Segment> round;
	bool stopped = false;
	for (const Piece &p : m_pieces)
	{
		if (p.line < 0)
		{
			if (MayDig(p.left))
				round.push_back(p.at);
			else
				stopped = true;
			continue;
		}
		if (!levelgeometry::ComputeInsideLoops(m_outline, Along(p.at, 0.5)))
			continue;
		const bool right = MayDig(p.right), left = MayDig(p.left);
		if (right != left)
			round.push_back(left ? p.at : Segment{ p.at.b, p.at.a });
		stopped = stopped || !right || !left;
	}
	if (stopped && (m_blast.flags & kDigClip) == 0)
		return false;
	for (const std::vector<int> &loop : stopped ? ComputeLoops(round) : std::vector<std::vector<int>>())
	{
		Loop room = { {}, 0 };
		for (int i : loop)
		{
			room.edges.push_back(round[i]);
			room.area += Twice(round[i]) / 2;
		}
		if (room.area > 0)
			m_rooms.push_back(room);
	}
	return true;
}

void Digger::FindTouched()
{
	std::set<int> found;
	const int in = m.SectorAt(m_blast.centre);
	if (IsPit(in))
		found.insert(in);
	for (Piece &p : m_pieces)
	{
		p.blastRight = Blown(Beside(p.at, false));
		p.blastLeft = Blown(Beside(p.at, true));
		if (p.blastRight && IsPit(p.right))
			found.insert(p.right);
		if (p.blastLeft && IsPit(p.left))
			found.insert(p.left);
	}
	m_touched.assign(found.begin(), found.end());
	// [Doruk-Aksoy] Pieces of one pit are as old as each other, and stay by sector so that every machine joins the same.
	std::stable_sort(m_touched.begin(), m_touched.end(), [this](int a, int b) { return m.pits.at(a).order < m.pits.at(b).order; });
}

double Digger::DistanceTo(int pit) const
{
	if (m.SectorAt(m_blast.centre) == pit)
		return 0;
	double least = 1e9;
	for (int l : m.LinesOfSector(pit))
		least = std::min(least, levelgeometry::ComputeNearestOnLine(m.SegmentOf(l), m_blast.centre).distance);
	return least;
}

void Digger::ChooseJoined()
{
	if ((m_blast.flags & kDigNearest) == 0 || m_touched.empty())
		return;
	const int nearest = *std::min_element(m_touched.begin(), m_touched.end(), [this](int a, int b) { return DistanceTo(a) < DistanceTo(b); });
	m_touched.assign(1, nearest);
}

int Digger::NewLabel(int like, bool blast)
{
	const int label = NewRegion(int(m_new.size()));
	m_new.push_back(DigRegion{ label, -1, like, {}, blast, 0 });
	return label;
}

// [Doruk-Aksoy] What a place is part of afterwards, by the sector it was in and whether the blast reached it.
int Digger::After(int sector, bool blown)
{
	const bool joined = std::find(m_touched.begin(), m_touched.end(), sector) != m_touched.end();
	const int shape = m_blast.flags & kDigShapes;
	if (joined && shape == kDigMerge)
		return m_touched[0];
	if (!blown || !(IsGround(sector) || (joined && shape == kDigPieces)))
		return sector;
	const std::map<int, int>::const_iterator known = m_labels.find(sector);
	if (known != m_labels.end())
		return known->second;
	int label = sector;
	if (IsGround(sector))
		label = shape == kDigMerge && !m_touched.empty() ? m_touched[0] : NewLabel(sector, true);
	else
	{
		// [Doruk-Aksoy] A pit the blast covers all of stays the sector it was.
		const bool stays = std::any_of(m_pieces.begin(), m_pieces.end(), [sector](const Piece &p) { return (p.right == sector && !p.blastRight) || (p.left == sector && !p.blastLeft); });
		if (stays)
		{
			label = NewLabel(sector, true);
			m_new.back().joined.push_back(sector);
		}
	}
	m_labels[sector] = label;
	return label;
}

void Digger::Label()
{
	for (Piece &p : m_pieces)
	{
		p.front = After(p.right, p.blastRight);
		p.back = After(p.left, p.blastLeft);
	}
}

// [Doruk-Aksoy] Ground left standing with only what was dug round it falls in, all of it or only what is less than the blast, unless something of the map stands on it.
void Digger::DropIslands()
{
	if ((m_blast.flags & kDigFallIn) == 0)
		return;
	const auto dug = [this](int label) { return label < -1 || IsPit(label); };
	std::vector<Segment> edges;
	std::vector<Piece *> of;
	for (Piece &p : m_pieces)
	{
		if (IsGround(p.back) && dug(p.front))
			edges.push_back(p.at);
		else if (IsGround(p.front) && dug(p.back))
			edges.push_back(Segment{ p.at.b, p.at.a });
		else
			continue;
		of.push_back(&p);
	}
	const double blast = BlastArea();
	for (const std::vector<int> &loop : ComputeLoops(edges))
	{
		std::vector<Segment> round;
		std::set<int> own;
		double area = 0;
		Box box = ComputeBoxOf(edges[loop[0]]);
		for (int i : loop)
		{
			round.push_back(edges[i]);
			own.insert(of[i]->line);
			area += Twice(edges[i]) / 2;
			ComputeWiden(box, edges[i].a);
		}
		if (area <= 0 || ((m_blast.flags & kDigNoIslands) == 0 && area >= blast))
			continue;
		const std::vector<int> near = m.LinesNear(box);
		if (std::any_of(near.begin(), near.end(), [&](int l) { return own.count(l) == 0 && levelgeometry::ComputeInsideLoops(round, Along(m.SegmentOf(l), 0.5)); }))
			continue;
		const int into = After(m_ground, true);
		for (int i : loop)
			(IsGround(of[i]->front) ? of[i]->front : of[i]->back) = into;
	}
}

double Digger::BlastArea() const
{
	double area = 0;
	for (const Segment &edge : m_outline)
		area += Twice(edge) / 2;
	return area;
}

void Digger::Report(DigPlan &plan) const
{
	plan.ground = m_ground;
	plan.blown = BlastArea();
	plan.centre = m_blast.centre;
	std::map<int, double> areas;
	const Piece *last = nullptr;
	for (const Piece &p : m_pieces)
	{
		areas[p.back] += Twice(p.at) / 2;
		areas[p.front] -= Twice(p.at) / 2;
		if (p.line < 0 && p.front != p.back)
			plan.walls.push_back(DigWall{ p.at.a, p.at.b, p.front, p.back });
		if (p.line < 0)
			continue;
		// [Doruk-Aksoy] Two pieces alike on both sides have no wall between them either, so the line stays whole there.
		const bool goesOn = last != nullptr && last->line == p.line && last->front == p.front && last->back == p.back;
		const bool cut = last != nullptr && last->line == p.line && !goesOn;
		if (cut && (plan.cuts.empty() || plan.cuts.back().line != p.line))
			plan.cuts.push_back(DigCut{ p.line, {} });
		if (cut)
			plan.cuts.back().at.push_back(p.at.a);
		last = &p;
		// [Doruk-Aksoy] One of the map's own stays, whatever is beside it.
		const bool goes = p.front == p.back && p.right != p.left && p.line >= m.LoadedLines() && m.lines[p.line].like < 0;
		if (!goesOn && (goes || p.front != p.right || p.back != p.left))
			plan.pieces.push_back(DigPiece{ p.line, plan.cuts.empty() || plan.cuts.back().line != p.line ? 0 : int(plan.cuts.back().at.size()), p.front, p.back, goes });
	}
	for (int pit : m_touched)
	{
		if (areas[pit] <= 0)
			plan.gone.push_back(pit);
	}
	for (int pit : m_touched)
	{
		const bool merged = (m_blast.flags & kDigShapes) == kDigMerge;
		if (merged && pit != m_touched[0])
			continue;
		const bool blown = merged || (m_labels.count(pit) != 0 && m_labels.at(pit) == pit);
		plan.regions.push_back(DigRegion{ pit, pit, pit, merged ? m_touched : std::vector<int>(1, pit), blown, areas[pit] });
	}
	for (const DigRegion &r : m_new)
	{
		plan.regions.push_back(r);
		plan.regions.back().area = areas[r.label];
	}
}

DigPlan Digger::Plan()
{
	DigPlan plan;
	const int in = m.SectorAt(m_blast.centre);
	if (in < 0 || !MayDig(in) || !Reaches())
		return plan;
	FindTouched();
	if ((m_blast.flags & kDigAlone) != 0 && m_touched.size() > 1)
		return plan;
	ChooseJoined();
	Label();
	DropIslands();
	plan.middle = After(in, true);
	Report(plan);
	return plan;
}

} // namespace

bool ComputeDigFlagsKnown(int flags)
{
	return (flags & ~kDigFlags) == 0 && (flags & kDigShapes) != kDigShapes && (flags & kDigDepths) != kDigDepths;
}

std::vector<std::vector<int>> ComputeLoops(const std::vector<Segment> &edges)
{
	std::map<Key, std::vector<int>> from;
	for (size_t i = 0; i < edges.size(); i++)
		from[KeyOf(edges[i].a)].push_back(int(i));
	std::vector<bool> used(edges.size(), false);
	std::vector<std::vector<int>> loops;
	for (size_t first = 0; first < edges.size(); first++)
	{
		std::vector<int> loop;
		for (int at = int(first); at >= 0 && !used[at];)
		{
			used[at] = true;
			loop.push_back(at);
			const Segment &s = edges[at];
			int next = -1;
			double sharpest = -4;
			for (int i : from[KeyOf(s.b)])
			{
				const double dx = s.b.x - s.a.x, dy = s.b.y - s.a.y, ex = edges[i].b.x - edges[i].a.x, ey = edges[i].b.y - edges[i].a.y;
				const double turn = std::atan2(dx * ey - dy * ex, dx * ex + dy * ey);
				if (turn > sharpest)
				{
					sharpest = turn;
					next = i;
				}
			}
			at = next;
		}
		if (!loop.empty() && KeyOf(edges[loop.back()].b) == KeyOf(edges[loop[0]].a))
			loops.push_back(loop);
	}
	return loops;
}

DigPlan ComputeDigPlan(const MapModel &model, const Blast &blast)
{
	for (int i = 0; i < kTries; i++)
	{
		// [Doruk-Aksoy] Each try turned by another part of a side's angle, and a little smaller.
		const double turn = i * 0.61803398874989485 - std::floor(i * 0.61803398874989485);
		const std::vector<Point> corners = ComputeRoughPolygon(blast.centre, blast.radius * (1 - i * 0.001), blast.corners, blast.angle + turn * 2 * 3.14159265358979323846 / blast.corners, blast.rough);
		Digger digger(model, blast, corners);
		if (digger.Cut())
			return digger.Plan();
	}
	return DigPlan();
}

// [Doruk-Aksoy] Does what a plan says, each region's sector by its label; none when no slots are left for it.
std::map<int, int> MapModel::Reshape(const DigPlan &plan, int tag)
{
	std::map<int, int> sectors;
	int cuts = 0, fresh = 0;
	for (const DigCut &c : plan.cuts)
		cuts += int(c.at.size());
	for (const DigRegion &r : plan.regions)
		fresh += r.sector < 0 ? 1 : 0;
	if (!HasRoom(cuts + int(plan.walls.size()), fresh))
		return sectors;
	std::map<Key, int> corners;
	std::map<int, std::vector<int>> parts;
	for (const DigCut &c : plan.cuts)
	{
		std::vector<int> &line = parts[c.line];
		line.push_back(c.line);
		for (const Point &at : c.at)
		{
			corners[KeyOf(at)] = SplitAt(line.back(), at);
			line.push_back(changes.back().lines[0]);
		}
	}
	Change c = {};
	c.kind = Change::kDig;
	c.parent = plan.ground;
	c.sector = -1;
	c.tag = tag;
	// [Doruk-Aksoy] New walls look like those of the pit they join, or like the ground's nearest.
	SectorAt(plan.centre, &c.line);
	for (const DigRegion &r : plan.regions)
	{
		for (int line : r.joined.empty() ? std::vector<int>() : LinesOfSector(r.joined[0]))
			c.line = line >= m_loadedLines && lines[line].like < 0 ? line : c.line;
	}
	for (const DigRegion &r : plan.regions)
	{
		sectors[r.label] = r.sector;
		if (r.sector >= 0)
			continue;
		const int made = TakeSector(ModelSector{ r.like < m_loadedSectors ? r.like : added[r.like - m_loadedSectors].like, tag, false });
		sectors[r.label] = made;
		c.made.push_back(Change::Made{ made, r.like, tag });
	}
	const auto sectorOf = [&sectors](int label) { return label < -1 ? sectors[label] : label; };
	const auto cornerAt = [&](const Point &at) {
		const std::pair<std::map<Key, int>::iterator, bool> known = corners.insert(std::make_pair(KeyOf(at), -1));
		if (known.second)
		{
			known.first->second = TakeVertex(at);
			c.vertices.push_back(known.first->second);
		}
		return known.first->second;
	};
	for (const DigPiece &p : plan.pieces)
	{
		const int line = parts.count(p.line) != 0 ? parts[p.line][p.piece] : p.line;
		Unfile(line);
		lines[line].front = sectorOf(p.front);
		lines[line].back = sectorOf(p.back);
		lines[line].gone = p.gone;
		File(line);
		c.sides.push_back(Change::Sides{ line, lines[line].front, lines[line].back, false, p.gone });
		c.lines.push_back(line);
	}
	for (const DigWall &w : plan.walls)
	{
		const int from = cornerAt(w.a), to = cornerAt(w.b);
		const int line = TakeLine(ModelLine{ from, to, sectorOf(w.front), sectorOf(w.back), false });
		c.sides.push_back(Change::Sides{ line, lines[line].front, lines[line].back, true, false });
		c.lines.push_back(line);
	}
	for (int pit : plan.gone)
	{
		DropFloors(pit);
		added[pit - m_loadedSectors].gone = true;
		c.dropped.push_back(pit);
	}
	changes.push_back(c);
	return sectors;
}

int MapModel::Dig(const Blast &blast, double depth, double most)
{
	const DigPlan plan = ComputeDigPlan(*this, blast);
	const std::map<int, int> sectors = plan.middle == -1 ? std::map<int, int>() : Reshape(plan, blast.tag);
	if (sectors.empty())
		return -1;
	const size_t change = changes.size() - 1;
	// [Doruk-Aksoy] A lump is no dig of its own: it has had those of the hole it is in, and is only deeper or less deep.
	const bool lump = !blast.only.empty();
	const int order = ++digs;
	std::map<int, Pit> after;
	for (const DigRegion &r : plan.regions)
	{
		// [Doruk-Aksoy] All the earth of the blast went out of a pit that joined it, but only its own share out of a piece.
		const bool whole = (blast.flags & kDigShapes) == kDigMerge;
		Pit pit = { plan.ground, order, ComputeDigRecord(depth, order, whole ? plan.blown : r.area) };
		bool first = !r.blast || lump;
		for (int joined : r.joined)
		{
			const Pit &was = pits.at(joined);
			const DigRecord part = whole ? was.digs : ComputePartRecord(was.digs, r.area);
			pit.digs = first ? part : ComputeJoinedRecord(pit.digs, part);
			pit.order = lump && r.sector < 0 ? order : std::min(pit.order, was.order);
			first = false;
		}
		pit.digs.area = r.area;
		if (r.blast)
			changes[change].depths.push_back(Change::Depth{ sectors.at(r.label), lump ? depth : ComputeDigDepth(pit.digs, blast.flags & kDigDepths, most) });
		if (r.blast && lump)
			pit.digs.volume = depth * r.area;
		after[sectors.at(r.label)] = pit;
	}
	for (int gone : plan.gone)
		pits.erase(gone);
	for (const std::pair<const int, Pit> &p : after)
		pits[p.first] = p.second;
	for (const DigRegion &r : plan.regions)
	{
		if (r.sector < 0)
			CopyFloors(r.like, sectors.at(r.label));
	}
	return plan.middle < -1 ? sectors.at(plan.middle) : plan.middle;
}

int MapModel::DigRough(const Blast &blast, double depth, double most)
{
	const size_t from = changes.size();
	const int middle = Dig(blast, depth, most);
	// [Doruk-Aksoy] The lumps go in what this blast dug and stop at its edges and at each other.
	std::map<int, double> dug;
	std::vector<int> only;
	for (size_t i = from; i < changes.size(); i++)
	{
		for (const Change::Depth &d : changes[i].depths)
		{
			dug[d.sector] = d.depth;
			only.push_back(d.sector);
		}
	}
	for (const Lump &l : middle < 0 ? std::vector<Lump>() : ComputeLumps(blast.centre, blast.radius, blast.rough))
	{
		const std::map<int, double>::const_iterator in = dug.find(SectorAt(l.centre));
		if (in == dug.end())
			continue;
		Roughness rough = blast.rough;
		rough.seed = l.seed;
		const double deep = std::max(1.0, in->second * l.depth);
		Dig(Blast{ l.centre, l.radius, l.corners, l.angle, blast.tag, kDigPieces | kDigClip, rough, only }, most > 0 ? std::min(deep, most) : deep, 0);
	}
	return middle;
}

}} // namespace zx::leveledit
