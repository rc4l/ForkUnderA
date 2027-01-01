// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/localtree_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

namespace zx { namespace leveledit {

// [Doruk-Aksoy] A directed line of unit length: how far a point lies off it, positive on its left, and along it.
struct LocalTree::Ray
{
	double x, y, dx, dy;
	double Off(const Point &p) const { return dx * (p.y - y) - dy * (p.x - x); }
	double Along(const Point &p) const { return dx * (p.x - x) + dy * (p.y - y); }
	bool Agrees(const Point &a, const Point &b) const { return dx * (b.x - a.x) + dy * (b.y - a.y) > 0; }
};

namespace {

// [Doruk-Aksoy] How far round a swept wall the tree is rebuilt, over its own rounding and the map's.
const double kSweptMargin = 1.0 / 8;
// [Doruk-Aksoy] How far from straight two edges may bend and still be one that something across them split.
const double kStraight = 1.0 / 64;
const double kWorldEdge = 1 << 20;
const int kDeepest = 256;
// [Doruk-Aksoy] A subtree of at most this many segs that stand is made anew so what moves is not divided in it.
const int kCutSegs = 3 * kCellSegs;
// [Doruk-Aksoy] ...and one of at most this many under a partition along a line that moves, which is only made anew once, as every partition along such a line then lies in a small part.
const int kMovingSegs = 64 * kCellSegs;
const double kVertexCell = 1.0 / 32;
const int kPlaces = 8192;
const size_t kStillShapes = 32;

Point Between(const Point &a, const Point &b, double da, double db)
{
	const double t = da / (da - db);
	return Point{ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
}

double Turn(const Point &a, const Point &b, const Point &c)
{
	return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

double Length(const Point &a, const Point &b)
{
	return std::hypot(b.x - a.x, b.y - a.y);
}

// [Doruk-Aksoy] The part of a convex outline where `off`, a distance along which it is linear, is not negative.
template <class Off>
std::vector<Point> KeepWhere(const std::vector<Point> &points, const Off &off)
{
	std::vector<Point> kept;
	for (size_t i = 0; i < points.size(); i++)
	{
		const Point &a = points[i], &b = points[(i + 1) % points.size()];
		const double da = off(a), db = off(b);
		if (da >= 0)
			kept.push_back(a);
		if ((da > 0 && db < 0) || (da < 0 && db > 0))
			kept.push_back(Between(a, b, da, db));
	}
	return kept;
}

// [Doruk-Aksoy] The hull of all the places a line or a shape was and is at and what else it is over, which holds every point whose sector it changed.
std::vector<Point> SweptHull(std::vector<Point> points)
{
	std::vector<Point> hull;
	std::sort(points.begin(), points.end(), [](const Point &a, const Point &b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
	for (int half = 0; half < 2; half++)
	{
		const size_t from = hull.size();
		for (const Point &p : points)
		{
			while (hull.size() >= from + 2 && Turn(hull[hull.size() - 2], hull.back(), p) <= 0)
				hull.pop_back();
			hull.push_back(p);
		}
		hull.pop_back();
		std::reverse(points.begin(), points.end());
	}
	return hull;
}

bool TwoSided(const ModelLine &l)
{
	return l.front >= 0 && l.back >= 0;
}

// [Doruk-Aksoy] An open edge about as short as a point, which what is across may have none for and nothing goes through.
bool Scrap(const Point &a, const Point &b, int line)
{
	return line < 0 && Length(a, b) <= 2 * kOneVertex;
}

int PlaceKey(const Point &at)
{
	const uint64_t col = uint64_t(int64_t(std::floor(at.x / kVertexCell))), row = uint64_t(int64_t(std::floor(at.y / kVertexCell)));
	return int(uint32_t(col * 73856093u) ^ uint32_t(row * 19349663u));
}

// [Doruk-Aksoy] A line's part of the area of what it goes round clockwise.
double Swept(const Point &a, const Point &b)
{
	return (b.x * a.y - a.x * b.y) / 2;
}

void WidenBy(Box &box, const Box &by)
{
	if (by.left > by.right)
		return;
	if (box.left > box.right)
		box = by;
	ComputeWiden(box, Point{ by.left, by.low });
	ComputeWiden(box, Point{ by.right, by.high });
}

bool Holds(const Box &box, const Box &other)
{
	return other.left > other.right || (box.left <= box.right && box.left <= other.left && box.right >= other.right && box.low <= other.low && box.high >= other.high);
}

} // namespace

LocalTree::Ray LocalTree::RayAlong(const Point &a, const Point &b)
{
	const double length = std::max(Length(a, b), 1e-12);
	return Ray{ a.x, a.y, (b.x - a.x) / length, (b.y - a.y) / length };
}

LocalTree::Ray LocalTree::RayOf(const TreeNode &n)
{
	return RayAlong(Point{ n.x, n.y }, Point{ n.x + n.dx, n.y + n.dy });
}

LocalTree::Placing::Placing(const Motion &motion) : at(motion), cosine(std::cos(motion.angle)), sine(std::sin(motion.angle)) {}

Point LocalTree::Placing::operator()(const Point &p) const
{
	const double x = p.x - at.centre.x, y = p.y - at.centre.y;
	return Point{ at.centre.x + at.dx + x * cosine - y * sine, at.centre.y + at.dy + x * sine + y * cosine };
}

Point LocalTree::Placing::Back(const Point &p) const
{
	const double x = p.x - at.centre.x - at.dx, y = p.y - at.centre.y - at.dy;
	return Point{ at.centre.x + x * cosine + y * sine, at.centre.y - x * sine + y * cosine };
}

void LocalTree::Touch(std::vector<int> &list, std::vector<char> &marks, int i)
{
	if (marks[i])
		return;
	marks[i] = 1;
	list.push_back(i);
}

void LocalTree::GiveRun(int first, int count)
{
	if (count <= 0)
		return;
	auto after = m_freeRuns.lower_bound(first);
	if (after != m_freeRuns.end() && first + count == after->first)
	{
		count += after->second;
		after = m_freeRuns.erase(after);
	}
	if (after != m_freeRuns.begin() && std::prev(after)->first + std::prev(after)->second == first)
	{
		std::prev(after)->second += count;
		return;
	}
	m_freeRuns[first] = count;
}

int LocalTree::TakeRun(int count)
{
	if (count == 0)
		return 0;
	for (auto run = m_freeRuns.begin(); run != m_freeRuns.end(); ++run)
	{
		if (run->second < count)
			continue;
		const int first = run->first, left = run->second - count;
		m_freeRuns.erase(run);
		if (left > 0)
			m_freeRuns[first + count] = left;
		return first;
	}
	return -1;
}

void LocalTree::NamePartitions()
{
	std::unordered_map<int, std::vector<int>> starts;
	for (const TreeLeaf &leaf : leaves)
	{
		for (int i = leaf.first; i < leaf.first + leaf.count; i++)
		{
			if (segs[i].line >= 0)
				starts[PlaceKey(vertices[segs[i].v1].at)].push_back(i);
		}
	}
	for (TreeNode &n : nodes)
	{
		const Ray ray = RayOf(n);
		const auto here = starts.find(PlaceKey(Point{ n.x, n.y }));
		for (size_t i = 0; here != starts.end() && i < here->second.size(); i++)
		{
			const TreeSeg &s = segs[here->second[i]];
			const Point &end = vertices[s.v2].at;
			if (std::fabs(ray.Off(end)) <= kStraight && ray.Agrees(Point{ n.x, n.y }, end))
				n.line = s.line;
		}
	}
}

int LocalTree::SpareSegs() const
{
	int spare = 0;
	for (const auto &run : m_freeRuns)
		spare += run.second;
	return spare;
}

Box LocalTree::LeafBox(int leaf) const
{
	Box box = kNoBox;
	for (int s = leaves[leaf].first; s < leaves[leaf].first + leaves[leaf].count; s++)
	{
		const Point &at = vertices[segs[s].v1].at;
		WidenBy(box, Box{ at.x, at.x, at.y, at.y });
	}
	return box;
}

void LocalTree::Adopt()
{
	std::vector<char> usedNode(nodes.size()), usedLeaf(leaves.size()), usedSeg(segs.size());
	for (TreeVertex &v : vertices)
		v.uses = 0;
	for (TreeNode &n : nodes)
		n.up = -1;
	for (TreeLeaf &l : leaves)
		l.up = -1;
	// [Doruk-Aksoy] Each node before those under it, so the counts add up backwards.
	std::vector<int> order(1, root);
	usedNode[root] = 1;
	for (size_t i = 0; i < order.size(); i++)
	{
		const int at = order[i];
		TreeNode &n = nodes[at];
		n.segs = 0;
		for (int c = 0; c < 2; c++)
		{
			if (n.child[c] >= 0)
			{
				nodes[n.child[c]].up = at * 2 + c;
				usedNode[n.child[c]] = 1;
				order.push_back(n.child[c]);
				continue;
			}
			TreeLeaf &leaf = leaves[~n.child[c]];
			leaf.up = at * 2 + c;
			leaf.room = leaf.count;
			usedLeaf[~n.child[c]] = 1;
			for (int s = leaf.first; s < leaf.first + leaf.count; s++)
			{
				usedSeg[s] = 1;
				segs[s].leaf = ~n.child[c];
				vertices[segs[s].v1].uses++;
			}
			n.segs += leaf.count;
		}
	}
	for (size_t i = order.size(); i-- > 1;)
		nodes[nodes[order[i]].up / 2].segs += nodes[order[i]].segs;
	const auto spare = [](const std::vector<char> &used, std::vector<int> &free) {
		free.clear();
		for (size_t i = used.size(); i-- > 0;)
		{
			if (!used[i])
				free.push_back(int(i));
		}
	};
	spare(usedNode, m_freeNodes);
	spare(usedLeaf, m_freeLeaves);
	std::vector<char> usedVertex(vertices.size());
	for (size_t i = 0; i < vertices.size(); i++)
		usedVertex[i] = vertices[i].own || vertices[i].uses > 0;
	spare(usedVertex, m_freeVertices);
	m_freeRuns.clear();
	for (size_t i = 0; i < segs.size(); i++)
	{
		if (!usedSeg[i])
			GiveRun(int(i), 1);
	}
	m_inCell.assign(leaves.size(), 0);
	m_leafMark.assign(leaves.size(), 0);
	m_nodeMark.assign(nodes.size(), 0);
	m_segMark.assign(segs.size(), 0);
	m_vertexMark.assign(vertices.size(), 0);
	m_places.assign(kPlaces, -1);
	m_offered.assign(vertices.size(), std::make_pair(-1, -1));
	m_leaving.assign(vertices.size(), -1);
	m_coreNode.assign(nodes.size(), 0);
	m_coreLeaf.assign(leaves.size(), 0);
	m_homeCore.assign(vertices.size(), 0);
	m_home.assign(vertices.size(), Point{ 0, 0 });
}

int LocalTree::LeafAt(const Point &at) const
{
	int child = root;
	while (child >= 0)
	{
		const TreeNode &n = nodes[child];
		child = n.child[n.dx * (at.y - n.y) - n.dy * (at.x - n.x) > 0 ? 1 : 0];
	}
	return ~child;
}

// [Doruk-Aksoy] A convex outline's part on each side of a ray, the right one first; a part with no inside comes out empty.
void LocalTree::SplitOutline(const Outline &outline, const Ray &ray, int tag, Outline (&parts)[2])
{
	const auto offOf = [&ray](const Point &p) {
		const double off = ray.Off(p);
		return std::fabs(off) <= kOnPartition ? 0 : off;
	};
	for (size_t i = 0; i < outline.size(); i++)
	{
		const Corner &a = outline[i], &b = outline[(i + 1) % outline.size()];
		const double da = offOf(a.at), db = offOf(b.at);
		for (int side = 0; side < 2; side++)
		{
			const double sa = side == 0 ? -da : da, sb = side == 0 ? -db : db;
			// [Doruk-Aksoy] Leaving this side, the edge goes on along the partition instead.
			if (sa >= 0)
				parts[side].push_back(Corner{ a.at, sa == 0 && sb < 0 ? tag : a.tag });
			if (sa > 0 && sb < 0)
				parts[side].push_back(Corner{ Between(a.at, b.at, da, db), tag });
			else if (sa < 0 && sb > 0)
				parts[side].push_back(Corner{ Between(a.at, b.at, da, db), a.tag });
		}
	}
	for (int side = 0; side < 2; side++)
	{
		bool inside = false;
		for (const Corner &c : parts[side])
			inside = inside || std::fabs(ray.Off(c.at)) > kOnPartition;
		if (!inside)
			parts[side].clear();
	}
}

// [Doruk-Aksoy] Notes the partitions along the long sides of a needle out into the void, whose near end may lie between two parts of the level.
void LocalTree::NoteNeedle(const Outline &outline)
{
	for (size_t i = 0; i < outline.size(); i++)
	{
		const Ray along = RayAlong(outline[i].at, outline[(i + 1) % outline.size()].at);
		for (size_t k = 0; k < i; k++)
		{
			const Ray other = RayAlong(outline[k].at, outline[(k + 1) % outline.size()].at);
			if (outline[i].tag >= 0 && outline[k].tag >= 0 && std::fabs(along.dx * other.dy - along.dy * other.dx) <= kOnPartition)
				m_along.push_back(std::make_pair(outline[i].tag, outline[k].tag));
		}
	}
}

void LocalTree::Gather(int child, Cell &cell)
{
	std::vector<int> stack(1, child);
	while (!stack.empty())
	{
		const int at = stack.back();
		stack.pop_back();
		if (at < 0)
		{
			cell.leaves.push_back(~at);
			m_inCell[~at] = 1;
			continue;
		}
		const auto kept = m_keptAt.find(at);
		if (kept != m_keptAt.end())
		{
			m_kept[kept->second].cell = int(&cell - m_cells.data());
			cell.cores.push_back(kept->second);
			continue;
		}
		cell.nodes.push_back(at);
		stack.push_back(nodes[at].child[1]);
		stack.push_back(nodes[at].child[0]);
	}
}

// [Doruk-Aksoy] Whether a partition runs through something that moved whole, whose inside it would divide for as long as that is there.
bool LocalTree::CutsShape(int node) const
{
	const Ray ray = RayOf(nodes[node]);
	return std::any_of(m_shapes.begin(), m_shapes.end(), [&ray](const Shape &shape) {
		const auto off = [&ray](const Point &p) { return ray.Off(p); };
		return std::any_of(shape.now.begin(), shape.now.end(), [&off](const Point &p) { return off(p) > kOnPartition; })
			&& std::any_of(shape.now.begin(), shape.now.end(), [&off](const Point &p) { return off(p) < -kOnPartition; }); });
}

void LocalTree::Descend(int child, int up, const Outline &outline, const std::vector<std::vector<Point>> &swept)
{
	if (swept.empty())
		return;
	// [Doruk-Aksoy] What parts a moving thing goes with it, so the tree is made anew from there on.
	const int still = child < 0 ? 0 : nodes[child].segs - m_movedUnder[child];
	if (up >= 0 && (still <= m_cellSegs || IsMoving(nodes[child]) || (still <= kCutSegs && CutsShape(child))))
	{
		m_cells.push_back(Cell{ up, child, child < 0 ? leaves[~child].count : nodes[child].segs, outline, {}, {}, {} });
		Gather(child, m_cells.back());
		return;
	}
	const Ray ray = RayOf(nodes[child]);
	Outline parts[2];
	SplitOutline(outline, ray, child, parts);
	for (int side = 0; side < 2; side++)
	{
		std::vector<std::vector<Point>> still;
		for (const std::vector<Point> &hull : swept)
		{
			std::vector<Point> part = KeepWhere(hull, [&ray, side](const Point &p) { return (side == 0 ? -ray.Off(p) : ray.Off(p)) + kSweptMargin; });
			if (!part.empty())
				still.push_back(std::move(part));
		}
		Descend(nodes[child].child[side], child * 2 + side, parts[side], still);
	}
}

// [Doruk-Aksoy] Each vertex on offer once, in the chain of its place, which none leaves during a rebuild.
void LocalTree::OfferVertex(int vertex)
{
	const int place = PlaceKey(vertices[vertex].at) & (kPlaces - 1);
	if (m_offered[vertex].first >= 0)
		return;
	m_offers.push_back(vertex);
	m_offered[vertex] = std::make_pair(place, m_places[place]);
	m_places[place] = vertex;
}

int LocalTree::SnapVertex(const Point &at)
{
	int best = -1, tried = -1;
	double nearest = kOneVertex;
	for (int corner = 0; corner < 4; corner++)
	{
		const int place = PlaceKey(Point{ at.x + (corner & 1 ? kOneVertex : -kOneVertex), at.y + (corner & 2 ? kOneVertex : -kOneVertex) }) & (kPlaces - 1);
		if (place == tried)
			continue;
		tried = place;
		for (int v = m_places[place]; v >= 0; v = m_offered[v].second)
		{
			const double d = Length(vertices[v].at, at);
			if (d < nearest || (d == nearest && (best < 0 || v < best)))
			{
				nearest = d;
				best = v;
			}
		}
	}
	if (best >= 0)
		return best;
	if (m_freeVertices.empty())
	{
		m_full = true;
		return 0;
	}
	const int made = m_freeVertices.back();
	m_freeVertices.pop_back();
	vertices[made] = TreeVertex{ ComputeSnapped(at), 0, false };
	m_homeCore[made] = 0;
	m_loose.push_back(made);
	Touch(m_change->vertices, m_vertexMark, made);
	OfferVertex(made);
	return made;
}

// [Doruk-Aksoy] Edges in a row across which only rebuilt parts lie become one again, so what those split there last time goes.
void LocalTree::JoinOpen(Work &work)
{
	for (size_t i = 0; i < work.edges.size() && work.edges.size() > 3;)
	{
		const size_t next = (i + 1) % work.edges.size();
		Edge &e = work.edges[i];
		const Edge &f = work.edges[next];
		const bool same = e.open && f.open && e.tag == f.tag && e.line == f.line && e.side == f.side;
		const Ray chord = RayAlong(vertices[e.a].at, vertices[f.b].at);
		if (!same || std::fabs(chord.Off(vertices[e.b].at)) > kStraight || !chord.Agrees(vertices[e.a].at, vertices[e.b].at))
		{
			i++;
			continue;
		}
		e.b = f.b;
		work.edges.erase(work.edges.begin() + next);
	}
}

// [Doruk-Aksoy] A leaf that stays, with its edges as they are.
LocalTree::Work &LocalTree::WorkFor(int leaf)
{
	const auto found = m_workOf.emplace(leaf, int(m_work.size()));
	if (found.second)
	{
		const TreeLeaf &l = leaves[leaf];
		m_work.push_back(Work{ leaf, l.sector, l.up, false, {} });
		for (int s = l.first; s < l.first + l.count; s++)
		{
			m_work.back().edges.push_back(Edge{ segs[s].v1, segs[s].v2, segs[s].line, segs[s].side, -1, s, segs[s].partner, false, -1, -1 });
			OfferVertex(segs[s].v1);
		}
	}
	return m_work[found.first->second];
}

// [Doruk-Aksoy] An edge on a part made anew, on whichever side of that part's outline it is nearest and runs along, either way.
void LocalTree::OpenEdge(Edge &edge, const Outline &outline) const
{
	edge.open = true;
	edge.old = edge.oldPartner = -1;
	double nearest = 0;
	const Point &a = vertices[edge.a].at, &b = vertices[edge.b].at;
	const double length = Length(a, b);
	for (size_t i = 0; i < outline.size(); i++)
	{
		const Ray along = RayAlong(outline[i].at, outline[(i + 1) % outline.size()].at);
		const double off = std::max(std::fabs(along.Off(a)), std::fabs(along.Off(b)));
		if (outline[i].tag >= 0 && std::fabs(along.Along(b) - along.Along(a)) > length / 2 && (edge.tag < 0 || off < nearest))
		{
			nearest = off;
			edge.tag = outline[i].tag;
		}
	}
}

// [Doruk-Aksoy] Each leaf beside the rebuilt parts, with its edges on them open to be split and paired anew.
void LocalTree::OpenNeighbours()
{
	const auto open = [this](int seg, const Outline &outline) {
		const int partner = segs[seg].partner;
		if (partner < 0 || m_inCell[segs[partner].leaf])
			return;
		const int beside = segs[partner].leaf;
		OpenEdge(WorkFor(beside).edges[partner - leaves[beside].first], outline);
	};
	// [Doruk-Aksoy] What a core that may stay has beside it is as any other part's, and the core's own leaves are opened once it is put back.
	for (const Kept &kept : m_kept)
	{
		for (int leaf : m_shapes[kept.shape].cores[kept.core].leaves)
			m_inCell[leaf] = 1;
	}
	for (const Cell &cell : m_cells)
	{
		for (int leaf : cell.leaves)
		{
			for (int s = leaves[leaf].first; s < leaves[leaf].first + leaves[leaf].count; s++)
				open(s, cell.outline);
		}
		for (int k : cell.cores)
		{
			for (int s : m_kept[k].open)
				open(s, cell.outline);
		}
	}
	for (const Kept &kept : m_kept)
	{
		for (int leaf : m_shapes[kept.shape].cores[kept.core].leaves)
			m_inCell[leaf] = 0;
	}
	for (Work &work : m_work)
		JoinOpen(work);
}

// [Doruk-Aksoy] Whether a core's subtree is all as it was recorded, since a rebuild that took any of it gave its number up.
bool LocalTree::Stands(const Core &core) const
{
	const auto of = [&core](const std::vector<int> &serials) { return [&core, &serials](int i) { return serials[i] == core.serial; }; };
	return core.serial > 0 && std::all_of(core.nodes.begin(), core.nodes.end(), of(m_coreNode)) && std::all_of(core.leaves.begin(), core.leaves.end(), of(m_coreLeaf));
}

// [Doruk-Aksoy] Whether an outline holds all of a core where it goes; it never holds more, as the same ways lead to both.
bool LocalTree::Fits(const Core &core, const Placing &placing, const Outline &outline)
{
	for (size_t i = 0; i < outline.size(); i++)
	{
		const Ray along = RayAlong(outline[i].at, outline[(i + 1) % outline.size()].at);
		for (const Point &corner : core.corners)
		{
			if (along.Off(placing(corner)) > kOnPartition)
				return false;
		}
	}
	return true;
}

// [Doruk-Aksoy] The vertices partitions made in the cores that may stay, put where their shapes went, those on the edge on offer to what is made round them.
void LocalTree::MoveCores()
{
	for (const Kept &kept : m_kept)
	{
		const Shape &shape = m_shapes[kept.shape];
		const Core &core = shape.cores[kept.core];
		const Placing placing(shape.at);
		for (int leaf : core.leaves)
		{
			for (int s = leaves[leaf].first; s < leaves[leaf].first + leaves[leaf].count; s++)
			{
				const int v = segs[s].v1;
				if (vertices[v].own)
					continue;
				vertices[v].at = ComputeSnapped(placing(m_home[v]));
				Touch(m_change->vertices, m_vertexMark, v);
			}
		}
		for (int s : kept.open)
		{
			OfferVertex(segs[s].v1);
			OfferVertex(segs[s].v2);
		}
	}
}

// [Doruk-Aksoy] A core back in the tree where its shape went, its edge open to be paired with what is made round it.
int LocalTree::PlaceCore(Kept &kept, const Outline &outline, int up)
{
	const Shape &shape = m_shapes[kept.shape];
	const Core &core = shape.cores[kept.core];
	const Placing placing(shape.at);
	kept.placed = true;
	for (size_t i = 0; i < core.nodes.size(); i++)
	{
		const Segment &ray = shape.nodes[core.ways[i]].ray;
		const Point from = placing(ray.a), to = placing(ray.b);
		TreeNode &n = nodes[core.nodes[i]];
		n.x = from.x;
		n.y = from.y;
		n.dx = to.x - from.x;
		n.dy = to.y - from.y;
		m_newNodes.push_back(core.nodes[i]);
		Touch(m_change->nodes, m_nodeMark, core.nodes[i]);
	}
	nodes[core.nodes[0]].up = up;
	std::vector<int> opened;
	for (int s : kept.open)
	{
		const int leaf = segs[s].leaf;
		if (m_workOf.count(leaf) == 0)
		{
			opened.push_back(leaf);
			CountLeaf(leaf, -1);
		}
		OpenEdge(WorkFor(leaf).edges[s - leaves[leaf].first], outline);
	}
	for (int leaf : opened)
		JoinOpen(m_work[m_workOf[leaf]]);
	return core.nodes[0];
}

// [Doruk-Aksoy] A core that has no whole place where its shape went gives up its subtree, which is then made anew as the rest is.
void LocalTree::DropCore(Kept &kept)
{
	const Core &core = m_shapes[kept.shape].cores[kept.core];
	for (int leaf : core.leaves)
		CountLeaf(leaf, -1);
	ReleaseParts(core.nodes, core.leaves);
	Cell &cell = m_cells[kept.cell];
	cell.nodes.insert(cell.nodes.end(), core.nodes.begin(), core.nodes.end());
	cell.leaves.insert(cell.leaves.end(), core.leaves.begin(), core.leaves.end());
}

// [Doruk-Aksoy] A core's subtree as it was made from its first node down, when each of its ways became one node, or else none.
void LocalTree::TakeCore(const Shape &shape, Core &core, int first)
{
	core.nodes.assign(first >= 0 ? 1 : 0, first);
	core.ways.assign(1, core.way);
	core.leaves.clear();
	bool whole = first >= 0;
	for (size_t i = 0; i < core.nodes.size() && whole; i++)
	{
		const TreeNode &n = nodes[core.nodes[i]];
		const Ways &w = shape.nodes[core.ways[i]];
		whole = n.line == w.line && (n.child[0] >= 0) == (w.child[0] >= 0) && (n.child[1] >= 0) == (w.child[1] >= 0);
		for (int c = 0; c < 2 && whole; c++)
		{
			if (n.child[c] < 0)
			{
				core.leaves.push_back(~n.child[c]);
				continue;
			}
			core.nodes.push_back(n.child[c]);
			core.ways.push_back(w.child[c]);
		}
	}
	core.serial = whole ? ++m_serial : 0;
	for (int n : core.nodes)
		m_coreNode[n] = core.serial;
	for (int leaf : core.leaves)
		m_coreLeaf[leaf] = core.serial;
	for (int leaf : core.leaves)
		TakeHomes(core, shape.at, leaf);
}

// [Doruk-Aksoy] Where the vertices partitions made of a core's leaf are when its shape is where it was worked out; one it had there keeps its place, so none creeps off.
void LocalTree::TakeHomes(const Core &core, const Motion &at, int leaf)
{
	const Placing placing(at);
	for (int s = leaves[leaf].first; s < leaves[leaf].first + leaves[leaf].count; s++)
	{
		const int v = segs[s].v1;
		if (vertices[v].own || m_homeCore[v] == core.serial)
			continue;
		m_homeCore[v] = core.serial;
		m_home[v] = placing.Back(vertices[v].at);
	}
}

// [Doruk-Aksoy] What this rebuild made of the shapes' cores, for the next one.
void LocalTree::TakeCores()
{
	for (; !m_made.empty(); m_made.pop_back())
	{
		Shape &shape = m_shapes[m_made.back().second.first];
		TakeCore(shape, shape.cores[m_made.back().second.second], m_made.back().first);
	}
	// [Doruk-Aksoy] A leaf of one that stayed may have new vertices on its edge.
	for (const Work &work : m_work)
	{
		const int serial = work.made ? 0 : m_coreLeaf[work.leaf];
		for (const std::vector<Shape> *list : { &m_shapes, &m_still })
		{
			for (size_t i = 0; i < list->size() && serial != 0; i++)
			{
				for (const Core &core : (*list)[i].cores)
				{
					if (core.serial == serial)
						TakeHomes(core, (*list)[i].at, work.leaf);
				}
			}
		}
	}
}

// [Doruk-Aksoy] The lines each rebuilt part had, but for those that moved, which any part may have now.
void LocalTree::CollectLines(const std::vector<TreeMove> &moves, std::vector<std::vector<int>> &lines)
{
	std::vector<int> moved;
	for (const TreeMove &m : moves)
	{
		if (m_moving[m.line] != 2)
			moved.push_back(m.line);
	}
	std::sort(moved.begin(), moved.end());
	for (const Cell &cell : m_cells)
	{
		std::vector<int> had = moved;
		for (int leaf : cell.leaves)
		{
			for (int s = leaves[leaf].first; s < leaves[leaf].first + leaves[leaf].count; s++)
			{
				if (segs[s].line >= 0)
					had.push_back(segs[s].line);
			}
		}
		std::sort(had.begin(), had.end());
		had.erase(std::unique(had.begin(), had.end()), had.end());
		had.erase(std::remove_if(had.begin(), had.end(), [this](int line) { return m_model->lines[line].gone || m_moving[line] == 2; }), had.end());
		for (int line : had)
		{
			OfferVertex(m_model->lines[line].v1);
			OfferVertex(m_model->lines[line].v2);
		}
		lines.push_back(std::move(had));
	}
	for (const Shape &shape : m_shapes)
	{
		for (int v : shape.corners)
			OfferVertex(v);
	}
}

void LocalTree::Release()
{
	std::vector<int> nodeList, leafList;
	for (const Cell &cell : m_cells)
	{
		nodeList.insert(nodeList.end(), cell.nodes.begin(), cell.nodes.end());
		leafList.insert(leafList.end(), cell.leaves.begin(), cell.leaves.end());
	}
	ReleaseParts(nodeList, leafList);
}

void LocalTree::ReleaseParts(const std::vector<int> &nodeList, const std::vector<int> &leafList)
{
	std::vector<int> leavesFreed = leafList, nodesFreed = nodeList;
	for (int leaf : leafList)
	{
		TreeLeaf &l = leaves[leaf];
		for (int s = l.first; s < l.first + l.count; s++)
		{
			vertices[segs[s].v1].uses--;
			m_loose.push_back(segs[s].v1);
			Touch(m_change->segs, m_segMark, s);
			segs[s] = TreeSeg{ 0, 0, -1, 0, -1, leaf };
		}
		GiveRun(l.first, l.room);
		l.first = l.count = l.room = 0;
		l.up = -1;
		Touch(m_change->leaves, m_leafMark, leaf);
		m_inCell[leaf] = 0;
		m_coreLeaf[leaf] = 0;
	}
	// [Doruk-Aksoy] Given out again from the lowest, so a part rebuilt alike keeps its numbers.
	std::sort(leavesFreed.rbegin(), leavesFreed.rend());
	m_freeLeaves.insert(m_freeLeaves.end(), leavesFreed.begin(), leavesFreed.end());
	std::sort(nodesFreed.rbegin(), nodesFreed.rend());
	for (int n : nodesFreed)
	{
		nodes[n].up = -1;
		m_coreNode[n] = 0;
		Touch(m_change->nodes, m_nodeMark, n);
	}
	m_freeNodes.insert(m_freeNodes.end(), nodesFreed.begin(), nodesFreed.end());
}

std::vector<LocalTree::Piece> LocalTree::PiecesIn(const Outline &outline, const std::vector<int> &lines) const
{
	std::vector<Piece> pieces;
	if (outline.empty())
		return pieces;
	std::vector<Ray> rays;
	for (size_t i = 0; i < outline.size(); i++)
		rays.push_back(RayAlong(outline[i].at, outline[(i + 1) % outline.size()].at));
	for (int line : lines)
	{
		const ModelLine &l = m_model->lines[line];
		Point a = m_model->vertices[l.v1], b = m_model->vertices[l.v2];
		const Point from = a, to = b;
		bool inside = Length(a, b) > 0, front = l.front >= 0, back = l.back >= 0;
		for (const Ray &ray : rays)
		{
			const double da = ray.Off(a), db = ray.Off(b);
			// [Doruk-Aksoy] On the outline itself only the side that faces in is this part's.
			if (std::max(std::fabs(da), std::fabs(db)) <= kOnPartition)
			{
				(ray.Agrees(from, to) ? back : front) = false;
				continue;
			}
			if (std::max(da, db) <= kOnPartition)
				continue;
			// [Doruk-Aksoy] One that only comes near the outline is all the other side's, as Build has it; cut here it would run on past its own end.
			if (std::min(da, db) >= -kOnPartition)
			{
				inside = false;
				break;
			}
			(da > 0 ? a : b) = Between(a, b, da, db);
		}
		if (!inside || Length(a, b) <= kOnPartition)
			continue;
		if (front)
			pieces.push_back(Piece{ a, b, line, 0 });
		if (back)
			pieces.push_back(Piece{ b, a, line, 1 });
	}
	return pieces;
}

// [Doruk-Aksoy] A piece's whole line, the way that has the piece's sector on its right.
LocalTree::Ray LocalTree::PieceRay(const Piece &piece) const
{
	const Segment s = m_model->SegmentOf(piece.line);
	return piece.side == 0 ? RayAlong(s.a, s.b) : RayAlong(s.b, s.a);
}

// [Doruk-Aksoy] The piece whose line parts the others best, or -1 when each lies in front of all the rest.
int LocalTree::PickPartition(const std::vector<Piece> &pieces) const
{
	int best = -1;
	double least = 0;
	for (size_t i = 0; i < pieces.size(); i++)
	{
		const Ray ray = PieceRay(pieces[i]);
		int front = 0, back = 0, split = 0;
		for (const Piece &p : pieces)
		{
			const double da = p.line == pieces[i].line ? 0 : ray.Off(p.a), db = p.line == pieces[i].line ? 0 : ray.Off(p.b);
			const bool left = std::max(da, db) > kOnPartition, right = std::min(da, db) < -kOnPartition;
			if (left && right)
				split++;
			else if (left || (!right && !ray.Agrees(p.a, p.b)))
				back++;
			else
				front++;
		}
		if (back + split == 0)
			continue;
		const double score = 8 * split + std::abs(front - back) + (ray.dx == 0 || ray.dy == 0 ? 0 : 4);
		if (best < 0 || score < least)
		{
			best = int(i);
			least = score;
		}
	}
	return best;
}

int LocalTree::NewNode(const Point &from, const Point &to, int line, int up)
{
	if (m_freeNodes.empty())
	{
		m_full = true;
		return -1;
	}
	const int at = m_freeNodes.back();
	m_freeNodes.pop_back();
	m_newNodes.push_back(at);
	Touch(m_change->nodes, m_nodeMark, at);
	TreeNode &n = nodes[at];
	n.x = from.x;
	n.y = from.y;
	n.dx = to.x - from.x;
	n.dy = to.y - from.y;
	n.up = up;
	n.line = line;
	return at;
}

// [Doruk-Aksoy] The pieces on each side of a ray, the right one first; those of the line the ray is along go by which way they face.
void LocalTree::PartPieces(const std::vector<Piece> &pieces, const Ray &ray, int line, std::vector<Piece> (&sides)[2])
{
	for (const Piece &p : pieces)
	{
		const double da = p.line == line ? 0 : ray.Off(p.a), db = p.line == line ? 0 : ray.Off(p.b);
		const bool left = std::max(da, db) > kOnPartition, right = std::min(da, db) < -kOnPartition;
		if (left && right)
		{
			const Point cut = Between(p.a, p.b, da, db);
			sides[da > 0 ? 1 : 0].push_back(Piece{ p.a, cut, p.line, p.side });
			sides[da > 0 ? 0 : 1].push_back(Piece{ cut, p.b, p.line, p.side });
			continue;
		}
		sides[left || (!right && !ray.Agrees(p.a, p.b)) ? 1 : 0].push_back(p);
	}
}

// [Doruk-Aksoy] A point inside an outline.
Point LocalTree::MiddleOf(const Outline &outline)
{
	Point middle = { 0, 0 };
	for (const Corner &c : outline)
	{
		middle.x += c.at.x / double(outline.size());
		middle.y += c.at.y / double(outline.size());
	}
	return middle;
}

// [Doruk-Aksoy] Whether a node parts the level along a line that moves, but not where that would make a very large part anew.
bool LocalTree::IsMoving(const TreeNode &node) const
{
	return node.line >= 0 && m_moving[node.line] != 0 && node.segs <= kMovingSegs;
}

// [Doruk-Aksoy] Parts the plane for a shape: first along each wall that has all of it on one side, so what is outside stays in few parts, then as any part of the level is.
int LocalTree::PartShape(Shape &shape, const std::vector<Piece> &pieces, int depth) const
{
	int pick = -1;
	for (size_t i = 0; i < pieces.size() && pick < 0 && depth < kDeepest; i++)
	{
		const Ray ray = PieceRay(pieces[i]);
		const auto within = [&ray](const Piece &p) { return std::max(ray.Off(p.a), ray.Off(p.b)) <= kOnPartition; };
		const auto parts = [&ray, &within](const Piece &p) { return within(p) && std::min(ray.Off(p.a), ray.Off(p.b)) >= -kOnPartition && !ray.Agrees(p.a, p.b); };
		if (std::all_of(pieces.begin(), pieces.end(), within) && std::any_of(pieces.begin(), pieces.end(), parts))
			pick = int(i);
	}
	if (pick < 0 && depth < kDeepest)
		pick = PickPartition(pieces);
	if (pick < 0)
	{
		Held held = { false, {} };
		for (const Piece &p : pieces)
			held.lines.push_back(p.line);
		std::sort(held.lines.begin(), held.lines.end());
		held.lines.erase(std::unique(held.lines.begin(), held.lines.end()), held.lines.end());
		// [Doruk-Aksoy] A part always has a piece, since only what lies on both sides is parted.
		const ModelLine &l = m_model->lines[pieces[0].line];
		const int sector = pieces[0].side == 0 ? l.front : l.back;
		held.inside = std::binary_search(shape.sectors.begin(), shape.sectors.end(), sector);
		shape.leaves.push_back(held);
		return ~(int(shape.leaves.size()) - 1);
	}
	const Segment whole = m_model->SegmentOf(pieces[pick].line);
	const Segment way = pieces[pick].side == 0 ? whole : Segment{ whole.b, whole.a };
	const Ray ray = RayAlong(way.a, way.b);
	const int at = int(shape.nodes.size());
	shape.nodes.push_back(Ways{ way, pieces[pick].line, { ~0, ~0 }, -1 });
	std::vector<Piece> sides[2];
	PartPieces(pieces, ray, pieces[pick].line, sides);
	for (int c = 0; c < 2; c++)
	{
		const int child = PartShape(shape, sides[c], depth + 1);
		shape.nodes[at].child[c] = child;
	}
	return at;
}

bool LocalTree::AllInside(const Shape &shape, int way)
{
	return way < 0 ? shape.leaves[~way].inside : AllInside(shape, shape.nodes[way].child[0]) && AllInside(shape, shape.nodes[way].child[1]);
}

// [Doruk-Aksoy] The parts of a shape that are all inside it, each the largest there and with walls all round.
void LocalTree::FindCores(Shape &shape, int way, const Outline &outline)
{
	if (way < 0)
		return;
	if (AllInside(shape, way))
	{
		Core core = { way, {} };
		for (const Corner &c : outline)
			core.corners.push_back(c.at);
		const bool bounded = std::all_of(core.corners.begin(), core.corners.end(), [](const Point &p) { return std::max(std::fabs(p.x), std::fabs(p.y)) < kWorldEdge / 2; });
		if (!bounded || core.corners.empty())
			return;
		shape.nodes[way].core = int(shape.cores.size());
		shape.cores.push_back(core);
		return;
	}
	Outline parts[2];
	SplitOutline(outline, RayAlong(shape.nodes[way].ray.a, shape.nodes[way].ray.b), -1, parts);
	for (int c = 0; c < 2; c++)
		FindCores(shape, shape.nodes[way].child[c], parts[c]);
}

LocalTree::Shape LocalTree::MakeShape(const std::vector<int> &sectors) const
{
	Shape shape = {};
	shape.sectors = sectors;
	std::sort(shape.sectors.begin(), shape.sectors.end());
	std::vector<Piece> pieces;
	for (int s : shape.sectors)
	{
		const std::vector<int> &own = m_model->LinesOfSector(s);
		shape.lines.insert(shape.lines.end(), own.begin(), own.end());
	}
	std::sort(shape.lines.begin(), shape.lines.end());
	shape.lines.erase(std::unique(shape.lines.begin(), shape.lines.end()), shape.lines.end());
	for (int line : shape.lines)
	{
		const ModelLine &l = m_model->lines[line];
		const Segment at = m_model->SegmentOf(line);
		if (l.front >= 0)
			pieces.push_back(Piece{ at.a, at.b, line, 0 });
		if (l.back >= 0)
			pieces.push_back(Piece{ at.b, at.a, line, 1 });
		shape.corners.push_back(l.v1);
		shape.corners.push_back(l.v2);
	}
	std::sort(shape.corners.begin(), shape.corners.end());
	shape.corners.erase(std::unique(shape.corners.begin(), shape.corners.end()), shape.corners.end());
	for (int v : shape.corners)
		shape.home.push_back(m_model->vertices[v]);
	for (int end = 0; end < 2; end++)
	{
		const Point from = shape.home[shape.far[0]];
		for (size_t i = 0; i < shape.home.size(); i++)
		{
			if (Length(from, shape.home[i]) > Length(from, shape.home[shape.far[end]]))
				shape.far[end] = int(i);
		}
	}
	shape.root = PartShape(shape, pieces, 0);
	FindCores(shape, shape.root, WholeWorld());
	shape.at = Motion{ 0, 0, 0, Point{ 0, 0 } };
	return shape;
}

// [Doruk-Aksoy] Whether a shape's corners are all where one move and turn takes them from where they were, which it then has.
bool LocalTree::Follows(Shape &shape) const
{
	const Point &a = shape.home[shape.far[0]], &b = shape.home[shape.far[1]];
	const Point &c = m_model->vertices[shape.corners[shape.far[0]]], &d = m_model->vertices[shape.corners[shape.far[1]]];
	const double angle = shape.at.angle;
	shape.at = Motion{ c.x - a.x, c.y - a.y, std::atan2(d.y - c.y, d.x - c.x) - std::atan2(b.y - a.y, b.x - a.x), a };
	shape.turned = angle != shape.at.angle;
	const double cosine = std::cos(shape.at.angle), sine = std::sin(shape.at.angle);
	for (size_t i = 0; i < shape.corners.size(); i++)
	{
		const double x = shape.home[i].x - a.x, y = shape.home[i].y - a.y;
		const Point &now = m_model->vertices[shape.corners[i]];
		if (std::fabs(c.x + x * cosine - y * sine - now.x) > kOnPartition / 4 || std::fabs(c.y + x * sine + y * cosine - now.y) > kOnPartition / 4)
			return false;
	}
	return true;
}

// [Doruk-Aksoy] The shapes of what moved whole: those it had are kept while their lines are the same and stand to each other as they did.
void LocalTree::FindShapes(const std::vector<TreeMove> &moves, const std::vector<std::vector<int>> &groups)
{
	const auto changes = [this, &moves](const std::vector<int> &sectors) {
		return std::any_of(moves.begin(), moves.end(), [this, &sectors](const TreeMove &m) {
			const ModelLine &l = m_model->lines[m.line];
			const auto has = [&sectors](int s) { return std::binary_search(sectors.begin(), sectors.end(), s); };
			return m_sided[m.line] && (has(l.front) || has(l.back) || has(m.front) || has(m.back)); });
	};
	m_sided.assign(m_model->lines.size(), 0);
	for (const TreeMove &m : moves)
	{
		const ModelLine &l = m_model->lines[m.line];
		m_sided[m.line] = m.made || m.gone || l.front != m.front || l.back != m.back;
	}
	std::vector<Shape> had;
	had.swap(m_shapes);
	for (Shape &still : m_still)
		had.push_back(std::move(still));
	m_still.clear();
	m_moving.assign(m_model->lines.size(), 0);
	m_movedFrom.assign(m_model->lines.size(), Segment{ Point{ 0, 0 }, Point{ 0, 0 } });
	for (const TreeMove &m : moves)
	{
		m_moving[m.line] = 1;
		m_movedFrom[m.line] = m.was;
	}
	for (std::vector<int> sectors : groups)
	{
		std::sort(sectors.begin(), sectors.end());
		std::vector<int> lines;
		for (int s : sectors)
		{
			const std::vector<int> &own = m_model->LinesOfSector(s);
			lines.insert(lines.end(), own.begin(), own.end());
		}
		const bool whole = std::all_of(lines.begin(), lines.end(), [this](int line) { return m_moving[line] == 1; });
		// [Doruk-Aksoy] A group in two at once, or with a line that is new, gone or stood still, is made line by line, and so is a small one, which that is as quick for.
		if (!whole || lines.size() < 12 || changes(sectors))
			continue;
		std::sort(lines.begin(), lines.end());
		lines.erase(std::unique(lines.begin(), lines.end()), lines.end());
		const auto same = std::find_if(had.begin(), had.end(), [&sectors](const Shape &h) { return h.sectors == sectors; });
		Shape shape = same != had.end() ? std::move(*same) : MakeShape(sectors);
		if (same != had.end() && (shape.lines != lines || !Follows(shape)))
			shape = MakeShape(sectors);
		shape.now.clear();
		for (int v : shape.corners)
			shape.now.push_back(m_model->vertices[v]);
		shape.now = SweptHull(shape.now);
		shape.hull.clear();
		for (int line : shape.lines)
		{
			const Segment now = m_model->SegmentOf(line);
			for (const Point &p : { now.a, now.b, m_movedFrom[line].a, m_movedFrom[line].b })
				shape.hull.push_back(p);
			m_moving[line] = 2;
		}
		shape.hull = SweptHull(shape.hull);
		m_shapes.push_back(std::move(shape));
	}
	// [Doruk-Aksoy] Those that stand this time are kept for when they go on, unless a line of theirs came or went.
	for (Shape &h : had)
	{
		if (!h.sectors.empty() && m_still.size() < kStillShapes && !changes(h.sectors))
			m_still.push_back(std::move(h));
	}
}

// [Doruk-Aksoy] Whether a side of an outline has it and all of some points apart.
bool LocalTree::Beside(const Outline &outline, const std::vector<Point> &points)
{
	for (size_t i = 0; i < outline.size(); i++)
	{
		const Ray along = RayAlong(outline[i].at, outline[(i + 1) % outline.size()].at);
		if (std::all_of(points.begin(), points.end(), [&along](const Point &p) { return along.Off(p) >= -kOnPartition; }))
			return true;
	}
	return false;
}

// [Doruk-Aksoy] A part of the level with shapes in it, parted first along walls of theirs with some of them on each side, so none cuts through another.
int LocalTree::BuildApart(const Outline &outline, const std::vector<Piece> &pieces, const ShapeList &list, int up, int depth)
{
	int best = -1, bestWay = -1;
	size_t most = 0;
	for (size_t i = 0; i < list.size() && list.size() > 1 && !outline.empty() && !m_full && !m_freeNodes.empty(); i++)
	{
		const Shape &shape = m_shapes[list[i]];
		const Placing placing(shape.at);
		// [Doruk-Aksoy] The first ways are walls with all of it on their right.
		for (int way = shape.root; way >= 0 && shape.nodes[way].child[1] < 0 && !shape.leaves[~shape.nodes[way].child[1]].inside; way = shape.nodes[way].child[0])
		{
			const Ray ray = RayAlong(placing(shape.nodes[way].ray.a), placing(shape.nodes[way].ray.b));
			size_t right = 0, left = 0;
			for (int s : list)
			{
				bool isRight = true, isLeft = true;
				for (const Point &p : m_shapes[s].now)
				{
					isRight = isRight && ray.Off(p) <= kOnPartition;
					isLeft = isLeft && ray.Off(p) >= -kOnPartition;
				}
				right += isRight;
				left += isLeft && !isRight;
			}
			if (right + left < list.size() || std::min(right, left) <= most)
				continue;
			most = std::min(right, left);
			best = int(i);
			bestWay = way;
		}
	}
	if (best < 0)
		return BuildNext(outline, pieces, list, 0, up, depth);
	const Shape &shape = m_shapes[list[best]];
	const Placing placing(shape.at);
	const Ways &w = shape.nodes[bestWay];
	const Point from = placing(w.ray.a), to = placing(w.ray.b);
	const Ray ray = RayAlong(from, to);
	ShapeList lists[2];
	for (int s : list)
		lists[std::all_of(m_shapes[s].now.begin(), m_shapes[s].now.end(), [&ray](const Point &p) { return ray.Off(p) <= kOnPartition; }) ? 0 : 1].push_back(s);
	const int at = NewNode(from, to, w.line, up);
	Outline parts[2];
	SplitOutline(outline, ray, at, parts);
	std::vector<Piece> sides[2];
	PartPieces(pieces, ray, -1, sides);
	for (int c = 0; c < 2; c++)
	{
		const int child = BuildApart(parts[c], sides[c], lists[c], at * 2 + c, depth + 1);
		nodes[at].child[c] = child;
	}
	return at;
}

int LocalTree::BuildNext(const Outline &outline, const std::vector<Piece> &pieces, const ShapeList &list, size_t which, int up, int depth)
{
	return BuildShapes(outline, pieces, list, which, which < list.size() ? m_shapes[list[which]].root : 0, up, depth);
}

// [Doruk-Aksoy] A part of the level with the shapes in it, one after another: each parts it where it reaches, and what is outside them all is made as ever.
int LocalTree::BuildShapes(const Outline &outline, const std::vector<Piece> &pieces, const ShapeList &list, size_t which, int way, int up, int depth)
{
	if (which >= list.size() || outline.empty() || m_full || m_freeNodes.empty())
		return Build(outline, pieces, up, depth);
	const Shape &shape = m_shapes[list[which]];
	const Placing moved(shape.at);
	while (way >= 0)
	{
		const Ways &w = shape.nodes[way];
		if (w.core >= 0 && Fits(shape.cores[w.core], moved, outline))
		{
			for (Kept &kept : m_kept)
			{
				if (kept.shape == list[which] && kept.core == w.core && kept.cell == m_building)
					return PlaceCore(kept, outline, up);
			}
			m_made.push_back(std::make_pair(-1, std::make_pair(list[which], w.core)));
		}
		const Point from = moved(w.ray.a), to = moved(w.ray.b);
		const Ray ray = RayAlong(from, to);
		bool left = false, right = false;
		for (const Corner &c : outline)
		{
			const double off = ray.Off(c.at);
			left = left || off > kOnPartition;
			right = right || off < -kOnPartition;
		}
		if (left && right)
		{
			const int at = NewNode(from, to, w.line, up);
			if (!m_made.empty() && m_made.back().second == std::make_pair(list[which], w.core))
				m_made.back().first = at;
			Outline parts[2];
			SplitOutline(outline, ray, at, parts);
			std::vector<Piece> sides[2];
			PartPieces(pieces, ray, -1, sides);
			for (int c = 0; c < 2; c++)
			{
				const int child = BuildShapes(parts[c], sides[c], list, which, w.child[c], at * 2 + c, depth + 1);
				nodes[at].child[c] = child;
			}
			return at;
		}
		way = w.child[left ? 1 : 0];
	}
	const Held &held = shape.leaves[~way];
	if (held.inside)
		return MakeLeaf(outline, PiecesIn(outline, held.lines), up);
	// [Doruk-Aksoy] With no wall here to say which side is the void, as a shape's ways also cross out there.
	if (pieces.empty() && which + 1 == list.size() && m_model->SectorAt(MiddleOf(outline)) < 0)
	{
		NoteNeedle(outline);
		return MakeLeaf({}, pieces, up);
	}
	return BuildNext(outline, pieces, list, which + 1, up, depth);
}

int LocalTree::Build(const Outline &outline, const std::vector<Piece> &pieces, int up, int depth)
{
	const int pick = depth < kDeepest && !m_full ? PickPartition(pieces) : -1;
	if (pick < 0)
		return MakeLeaf(outline, pieces, up);
	const Segment whole = m_model->SegmentOf(pieces[pick].line);
	const bool front = pieces[pick].side == 0;
	const int at = NewNode(front ? whole.a : whole.b, front ? whole.b : whole.a, pieces[pick].line, up);
	if (at < 0)
		return MakeLeaf(outline, pieces, up);
	const Ray ray = RayOf(nodes[at]);
	Outline parts[2];
	SplitOutline(outline, ray, at, parts);
	std::vector<Piece> sides[2];
	PartPieces(pieces, ray, pieces[pick].line, sides);
	for (int c = 0; c < 2; c++)
	{
		const int child = Build(parts[c], sides[c], at * 2 + c, depth + 1);
		nodes[at].child[c] = child;
	}
	return at;
}

int LocalTree::MakeLeaf(Outline outline, const std::vector<Piece> &pieces, int up)
{
	if (m_freeLeaves.empty())
	{
		m_full = true;
		return ~0;
	}
	const int leaf = m_freeLeaves.back();
	m_freeLeaves.pop_back();
	leaves[leaf].up = up;
	Touch(m_change->leaves, m_leafMark, leaf);
	m_work.push_back(Work{ leaf, -1, up, true, {} });
	std::vector<Edge> &edges = m_work.back().edges;
	// [Doruk-Aksoy] What lies behind its walls is the void, since no wall is there.
	for (const Piece &p : pieces)
	{
		if (TwoSided(m_model->lines[p.line]))
			continue;
		Outline parts[2];
		SplitOutline(outline, PieceRay(p), -1, parts);
		if (!parts[1].empty())
			outline.swap(parts[0]);
	}
	std::vector<char> used(pieces.size());
	std::vector<int> corners;
	for (const Corner &c : outline)
		corners.push_back(SnapVertex(c.at));
	for (size_t i = 0; i < outline.size(); i++)
	{
		const Corner &from = outline[i], &to = outline[(i + 1) % outline.size()];
		const Ray along = RayAlong(from.at, to.at);
		std::vector<std::pair<double, int>> here;
		for (size_t p = 0; p < pieces.size(); p++)
		{
			const double off = std::max(std::fabs(along.Off(pieces[p].a)), std::fabs(along.Off(pieces[p].b)));
			if (!used[p] && off <= 4 * kOnPartition && along.Agrees(pieces[p].a, pieces[p].b))
			{
				here.push_back(std::make_pair(along.Along(pieces[p].a), int(p)));
				used[p] = 1;
			}
		}
		std::sort(here.begin(), here.end());
		int at = corners[i];
		const int end = corners[(i + 1) % outline.size()];
		const auto add = [&edges, &at, &from](int next, int line, int side) {
			if (next != at)
				edges.push_back(Edge{ at, next, line, side, from.tag, -1, -1, true, -1, -1 });
			at = next;
		};
		double reached = -kOneVertex;
		for (const std::pair<double, int> &h : here)
		{
			const Piece &p = pieces[h.second];
			if (along.Along(p.b) <= reached + kOneVertex)
				continue;
			reached = along.Along(p.b);
			add(SnapVertex(p.a), -1, 0);
			add(SnapVertex(p.b), p.line, p.side);
		}
		add(end, -1, 0);
	}
	// [Doruk-Aksoy] A piece in a part too thin to have it goes there and back, for Fold to hand on.
	for (size_t p = 0; p < pieces.size(); p++)
	{
		const int a = used[p] ? 0 : SnapVertex(pieces[p].a), b = used[p] ? 0 : SnapVertex(pieces[p].b);
		if (a == b)
			continue;
		edges.push_back(Edge{ a, b, pieces[p].line, pieces[p].side, -1, -1, -1, true, -1, -1 });
		edges.push_back(Edge{ b, a, -1, 0, -1, -1, -1, true, -1, -1 });
	}
	return ~leaf;
}

// [Doruk-Aksoy] Partitions with a leaf too thin to have an inside between them are one there, since what is past the leaf on either side meets once it folds away: each such one's name among them.
std::unordered_map<int, int> LocalTree::JoinedPartitions() const
{
	std::unordered_map<int, int> names;
	const auto nameOf = [&names](int tag) {
		int name = names.emplace(tag, tag).first->second;
		while (names[name] != name)
			name = names[name];
		return names[tag] = name;
	};
	// [Doruk-Aksoy] Only those side by side, as one across the others would put what is on them out of order.
	const auto join = [this, &names, &nameOf](int a, int b) {
		const Ray first = RayOf(nodes[a]), second = RayOf(nodes[b]);
		if (std::fabs(first.dx * second.dy - first.dy * second.dx) <= kOneVertex)
			names[nameOf(b)] = nameOf(a);
	};
	for (const std::pair<int, int> &two : m_along)
		join(two.first, two.second);
	for (const Work &work : m_work)
	{
		if (!work.made || work.edges.empty())
			continue;
		double area = 0, longest = 0;
		for (const Edge &e : work.edges)
		{
			area += Swept(vertices[e.a].at, vertices[e.b].at);
			longest = std::max(longest, Length(vertices[e.a].at, vertices[e.b].at));
		}
		if (std::fabs(area) > longest * kOneVertex)
			continue;
		int first = -1;
		for (const Edge &e : work.edges)
		{
			if (e.tag < 0 || Length(vertices[e.a].at, vertices[e.b].at) <= 2 * kOneVertex)
				continue;
			first = first < 0 ? e.tag : first;
			join(first, e.tag);
		}
	}
	for (auto &n : names)
		n.second = nameOf(n.first);
	return names;
}

// [Doruk-Aksoy] Splits every open edge where the other side of its partition has a vertex, so both sides have the same ones.
void LocalTree::Stitch()
{
	struct On { int name, tag, work, edge; };
	struct Mark { double along; int vertex, tag; };
	std::vector<On> on;
	const std::unordered_map<int, int> same = JoinedPartitions();
	for (size_t w = 0; w < m_work.size(); w++)
	{
		for (size_t e = 0; e < m_work[w].edges.size(); e++)
		{
			const int tag = m_work[w].edges[e].open ? m_work[w].edges[e].tag : -1;
			if (tag < 0)
				continue;
			const auto joined = same.empty() ? same.end() : same.find(tag);
			on.push_back(On{ joined != same.end() ? joined->second : tag, tag, int(w), int(e) });
		}
	}
	std::sort(on.begin(), on.end(), [](const On &a, const On &b) { return a.name < b.name || (a.name == b.name && (a.work < b.work || (a.work == b.work && a.edge < b.edge))); });
	// [Doruk-Aksoy] Each cut edge's place in m_work and its run of vertices in `points`.
	struct Cut { int work, edge; size_t from, to; };
	std::vector<Cut> cuts;
	std::vector<int> points;
	std::vector<Mark> marks;
	const auto before = [](const Mark &a, const Mark &b) { return a.along < b.along || (a.along == b.along && (a.vertex < b.vertex || (a.vertex == b.vertex && a.tag < b.tag))); };
	for (size_t from = 0, to = 0; from < on.size(); from = to)
	{
		while (to < on.size() && on[to].name == on[from].name)
			to++;
		const Ray ray = RayOf(nodes[on[from].name]);
		marks.clear();
		for (size_t i = from; i < to; i++)
		{
			const Edge &e = m_work[on[i].work].edges[on[i].edge];
			marks.push_back(Mark{ ray.Along(vertices[e.a].at), e.a, on[i].tag });
			marks.push_back(Mark{ ray.Along(vertices[e.b].at), e.b, on[i].tag });
		}
		std::sort(marks.begin(), marks.end(), before);
		for (size_t i = from; i < to; i++)
		{
			const Edge &e = m_work[on[i].work].edges[on[i].edge];
			const double a = ray.Along(vertices[e.a].at), b = ray.Along(vertices[e.b].at);
			const Ray own = RayOf(nodes[on[i].tag]);
			const size_t start = points.size();
			for (auto m = std::upper_bound(marks.begin(), marks.end(), Mark{ std::min(a, b), int(vertices.size()), 0 }, before); m != marks.end() && m->along < std::max(a, b); ++m)
			{
				// [Doruk-Aksoy] One of a partition only joined to this one must be on it, as further along the two part; by the partition, not the edge, so its two sides agree.
				if (m->vertex == e.a || m->vertex == e.b || (points.size() > start && points.back() == m->vertex) || (m->tag != on[i].tag && std::fabs(own.Off(vertices[m->vertex].at)) > kOneVertex))
					continue;
				points.push_back(m->vertex);
			}
			if (points.size() == start)
				continue;
			if (a > b)
				std::reverse(points.begin() + start, points.end());
			cuts.push_back(Cut{ on[i].work, on[i].edge, start, points.size() });
		}
	}
	std::sort(cuts.begin(), cuts.end(), [](const Cut &a, const Cut &b) { return a.work < b.work || (a.work == b.work && a.edge < b.edge); });
	for (size_t from = 0, to = 0; from < cuts.size(); from = to)
	{
		const int work = cuts[from].work;
		std::vector<Edge> split;
		for (size_t e = 0; e < m_work[work].edges.size(); e++)
		{
			Edge edge = m_work[work].edges[e];
			if (to < cuts.size() && cuts[to].work == work && cuts[to].edge == int(e))
			{
				const int end = edge.b;
				for (size_t k = cuts[to].from; k < cuts[to].to; k++)
				{
					edge.b = points[k];
					split.push_back(edge);
					edge.a = points[k];
				}
				edge.b = end;
				to++;
			}
			split.push_back(edge);
		}
		m_work[work].edges.swap(split);
	}
}

// [Doruk-Aksoy] A leaf too thin to have an inside runs along an edge and straight back; both go, and a wall on one is what the leaf past the other now has there.
void LocalTree::Fold()
{
	// [Doruk-Aksoy] A leaf out to the edge of the world lies in the void.
	for (Work &work : m_work)
	{
		const bool outside = std::any_of(work.edges.begin(), work.edges.end(), [this](const Edge &e) {
			return std::max(std::fabs(vertices[e.a].at.x), std::fabs(vertices[e.a].at.y)) >= kWorldEdge; });
		if (outside && work.made)
			work.edges.clear();
	}
	std::vector<Edge> walls;
	do
	{
		walls.clear();
		for (Work &work : m_work)
		{
			for (size_t i = 0; i < work.edges.size() && work.edges.size() > 1;)
			{
				const size_t next = (i + 1) % work.edges.size();
				const Edge e = work.edges[i], f = work.edges[next];
				if (e.a != f.b || e.b != f.a || !e.open || !f.open || (e.line >= 0 && f.line >= 0))
				{
					i++;
					continue;
				}
				if (e.line >= 0 || f.line >= 0)
					walls.push_back(e.line >= 0 ? e : f);
				work.edges.erase(work.edges.begin() + std::max(i, next));
				work.edges.erase(work.edges.begin() + std::min(i, next));
				i = 0;
			}
		}
		for (const Edge &wall : walls)
		{
			for (Work &work : m_work)
			{
				for (Edge &edge : work.edges)
				{
					if (edge.open && edge.line < 0 && edge.a == wall.a && edge.b == wall.b)
					{
						edge.line = wall.line;
						edge.side = wall.side;
					}
				}
			}
		}
	} while (!walls.empty());
}

void LocalTree::Pair()
{
	// [Doruk-Aksoy] Every open edge in a chain by the vertex it leaves; of two alike the last is the one that counts.
	struct Leaving { int work, edge, next; };
	std::vector<Leaving> open;
	for (size_t w = 0; w < m_work.size(); w++)
	{
		for (size_t e = 0; e < m_work[w].edges.size(); e++)
		{
			const Edge &edge = m_work[w].edges[e];
			if (!edge.open)
				continue;
			open.push_back(Leaving{ int(w), int(e), m_leaving[edge.a] });
			m_leaving[edge.a] = int(open.size()) - 1;
		}
	}
	const auto edgeAt = [this, &open](int at) -> Edge & { return m_work[open[at].work].edges[open[at].edge]; };
	const auto across = [this, &open, &edgeAt](const Edge &edge) {
		int at = m_leaving[edge.b];
		while (at >= 0 && edgeAt(at).b != edge.a)
			at = open[at].next;
		return at;
	};
	// [Doruk-Aksoy] A scrap of wall too short for one side to have kept is there all the same when the other side has it.
	for (size_t i = 0; i < open.size(); i++)
	{
		Edge &edge = edgeAt(int(i));
		const int other = edge.line < 0 ? across(edge) : -1;
		if (other < 0 || edgeAt(other).line < 0 || !TwoSided(m_model->lines[edgeAt(other).line]))
			continue;
		edge.line = edgeAt(other).line;
		edge.side = 1 - edgeAt(other).side;
	}
	for (size_t i = 0; i < open.size(); i++)
	{
		Edge &edge = edgeAt(int(i));
		const int other = across(edge);
		if (other >= 0 && edgeAt(other).line == edge.line && (edge.line < 0 || edgeAt(other).side != edge.side))
		{
			edge.mateWork = open[other].work;
			edge.mateEdge = open[other].edge;
		}
	}
	for (size_t i = 0; i < open.size(); i++)
		m_leaving[edgeAt(int(i)).a] = -1;
	for (size_t w = 0; w < m_work.size(); w++)
	{
		for (size_t e = 0; e < m_work[w].edges.size(); e++)
		{
			const Edge &edge = m_work[w].edges[e];
			if (!edge.open || (edge.line >= 0 && !TwoSided(m_model->lines[edge.line])))
				continue;
			const Edge *mate = edge.mateWork < 0 ? nullptr : &m_work[edge.mateWork].edges[edge.mateEdge];
			if ((mate == nullptr || mate->mateWork != int(w) || mate->mateEdge != int(e)) && !Scrap(vertices[edge.a].at, vertices[edge.b].at, edge.line))
				m_change->unpaired++;
		}
	}
}

// [Doruk-Aksoy] What the lines that moved now enclose more than they did, off their sectors' balances.
void LocalTree::CountLines(const std::vector<TreeMove> &moves)
{
	m_balance.clear();
	for (const TreeMove &m : moves)
	{
		const ModelLine &l = m_model->lines[m.line];
		const Segment now = m_model->SegmentOf(m.line);
		const auto count = [this](int front, int back, double area) {
			if (front >= 0)
				m_balance[front].off -= area;
			if (back >= 0)
				m_balance[back].off += area;
		};
		if (!m.gone)
			count(l.front, l.back, Swept(now.a, now.b));
		if (!m.made)
			count(m.front, m.back, -Swept(m.was.a, m.was.b));
	}
}

void LocalTree::CountLeaf(int leaf, double sign)
{
	const TreeLeaf &l = leaves[leaf];
	if (l.count == 0)
		return;
	Balance &balance = m_balance[l.sector];
	for (int s = l.first; s < l.first + l.count; s++)
	{
		const Point &a = vertices[segs[s].v1].at, &b = vertices[segs[s].v2].at;
		balance.off += sign * Swept(a, b);
		if (sign > 0 && segs[s].line >= 0)
			balance.walls += Length(a, b);
	}
}

int LocalTree::Misplaced() const
{
	return int(std::count_if(m_balance.begin(), m_balance.end(), [](const std::pair<const int, Balance> &b) {
		return std::fabs(b.second.off) > 0.5 + b.second.walls / 128; }));
}

// [Doruk-Aksoy] A new leaf is in its walls' sector, and one with no wall in the one it is open to.
void LocalTree::NameSectors()
{
	for (Work &work : m_work)
	{
		for (size_t e = 0; e < work.edges.size() && work.made; e++)
		{
			const Edge &edge = work.edges[e];
			if (edge.line < 0)
				continue;
			const ModelLine &l = m_model->lines[edge.line];
			if (work.sector < 0 || l.front != l.back)
				work.sector = edge.side == 0 ? l.front : l.back;
			if (l.front != l.back)
				break;
		}
	}
	for (bool named = true; named;)
	{
		named = false;
		for (Work &work : m_work)
		{
			for (size_t e = 0; e < work.edges.size() && work.sector < 0; e++)
			{
				const Edge &edge = work.edges[e];
				if (edge.line < 0 && edge.mateWork >= 0 && m_work[edge.mateWork].sector >= 0)
				{
					work.sector = m_work[edge.mateWork].sector;
					named = true;
				}
			}
		}
	}
	for (Work &work : m_work)
	{
		if (work.sector < 0 && !work.edges.empty())
			work.sector = m_model->SectorAt(vertices[work.edges[0].a].at);
		work.sector = std::max(work.sector, 0);
	}
}

void LocalTree::Emit()
{
	// [Doruk-Aksoy] Every leaf's run first, so partners can name each other's new places.
	std::vector<int> firsts;
	std::vector<char> same;
	for (const Work &work : m_work)
	{
		TreeLeaf &leaf = leaves[work.leaf];
		const int count = int(work.edges.size());
		// [Doruk-Aksoy] One that stays and has the edges it had keeps its segs, whatever is across from them, unless a line of theirs has other sectors.
		same.push_back(!work.made && count == leaf.count && std::equal(work.edges.begin(), work.edges.end(), segs.begin() + leaf.first, [this](const Edge &e, const TreeSeg &s) {
			return e.a == s.v1 && e.b == s.v2 && e.line == s.line && e.side == s.side && (e.line < 0 || !m_sided[e.line]); }) && leaf.sector == work.sector);
		if (same.back())
		{
			firsts.push_back(leaf.first);
			continue;
		}
		for (int s = leaf.first; s < leaf.first + leaf.count; s++)
		{
			vertices[segs[s].v1].uses--;
			m_loose.push_back(segs[s].v1);
			segs[s] = TreeSeg{ 0, 0, -1, 0, -1, work.leaf };
			Touch(m_change->segs, m_segMark, s);
		}
		if (count > leaf.room || work.made)
		{
			GiveRun(leaf.first, leaf.room);
			leaf.first = TakeRun(count);
			leaf.room = count;
			if (leaf.first < 0)
			{
				m_full = true;
				return;
			}
		}
		leaf.count = count;
		leaf.sector = work.sector;
		Touch(m_change->leaves, m_leafMark, work.leaf);
		firsts.push_back(leaf.first);
	}
	std::unordered_map<int, int> movedTo;
	for (size_t w = 0; w < m_work.size(); w++)
	{
		for (size_t e = 0; e < m_work[w].edges.size(); e++)
		{
			if (m_work[w].edges[e].old >= 0)
				movedTo[m_work[w].edges[e].old] = firsts[w] + int(e);
		}
	}
	for (size_t w = 0; w < m_work.size(); w++)
	{
		for (size_t e = 0; e < m_work[w].edges.size(); e++)
		{
			const Edge &edge = m_work[w].edges[e];
			const int at = firsts[w] + int(e);
			int partner = -1;
			if (edge.mateWork >= 0)
				partner = firsts[edge.mateWork] + edge.mateEdge;
			else if (edge.oldPartner >= 0)
			{
				const auto moved = movedTo.find(edge.oldPartner);
				partner = moved != movedTo.end() ? moved->second : edge.oldPartner;
				if (moved == movedTo.end() && segs[partner].partner != at)
				{
					segs[partner].partner = at;
					Touch(m_change->segs, m_segMark, partner);
				}
			}
			if (same[w] && segs[at].partner == partner)
				continue;
			segs[at] = TreeSeg{ edge.a, edge.b, edge.line, edge.side, partner, m_work[w].leaf };
			vertices[edge.a].uses += same[w] ? 0 : 1;
			Touch(m_change->segs, m_segMark, at);
		}
	}
}

// [Doruk-Aksoy] Every node above what changed holds its box and counts its segs.
void LocalTree::Widen(int up, const Box &box, int more)
{
	for (; up >= 0; up = nodes[up / 2].up)
	{
		TreeNode &n = nodes[up / 2];
		n.segs += more;
		if (Holds(n.box[up & 1], box))
			continue;
		WidenBy(n.box[up & 1], box);
		Touch(m_change->nodes, m_nodeMark, up / 2);
	}
}

void LocalTree::Settle()
{
	const auto measure = [this](int child, Box &box) {
		if (child < 0)
		{
			box = LeafBox(~child);
			return leaves[~child].count;
		}
		box = nodes[child].box[0];
		WidenBy(box, nodes[child].box[1]);
		return nodes[child].segs;
	};
	// [Doruk-Aksoy] Made parents first, so backwards each child is measured before what holds it.
	for (size_t i = m_newNodes.size(); i-- > 0;)
	{
		TreeNode &n = nodes[m_newNodes[i]];
		n.segs = 0;
		for (int c = 0; c < 2; c++)
			n.segs += measure(n.child[c], n.box[c]);
	}
	for (const Cell &cell : m_cells)
	{
		Box box;
		const int count = measure(cell.child, box);
		nodes[cell.up / 2].child[cell.up & 1] = cell.child;
		Touch(m_change->nodes, m_nodeMark, cell.up / 2);
		Widen(cell.up, box, count - cell.segs);
	}
}

bool LocalTree::Rebuild(const MapModel &model, const std::vector<TreeMove> &moves, TreeChange &change, const std::vector<std::vector<int>> &groups)
{
	m_model = &model;
	m_change = &change;
	m_full = false;
	change = TreeChange();
	// [Doruk-Aksoy] Parts whose edges don't all meet are made again as larger or smaller ones, which other lines divide.
	CountLines(moves);
	FindShapes(moves, groups);
	struct Way { int segs; bool shapes, turned; };
	const Way ways[] = { { kCellSegs, true, false }, { kCellSegs * 3, true, true }, { kCellSegs / 4, false, false }, { kCellSegs * 8, false, false } };
	std::vector<Shape> shapes;
	bool made = true;
	for (const Way &way : ways)
	{
		m_cellSegs = way.segs;
		// [Doruk-Aksoy] Shapes one after another the other way part the level elsewhere, and without them their lines are as any others.
		if (way.turned)
			std::reverse(m_shapes.begin(), m_shapes.end());
		if (!way.shapes && !m_shapes.empty())
		{
			shapes.swap(m_shapes);
			std::replace(m_moving.begin(), m_moving.end(), char(2), char(1));
		}
		change.tries++;
		change.unpaired = 0;
		made = RebuildOnce(moves);
		change.misplaced = Misplaced();
		if (!made || change.Sound())
			break;
	}
	if (!shapes.empty())
		shapes.swap(m_shapes);
	const auto clear = [](const std::vector<int> &list, std::vector<char> &marks) {
		for (int i : list)
			marks[i] = 0;
	};
	clear(change.nodes, m_nodeMark);
	clear(change.leaves, m_leafMark);
	clear(change.segs, m_segMark);
	clear(change.vertices, m_vertexMark);
	return made;
}

// [Doruk-Aksoy] The cores of what moved that still stand, which may stay as they are.
void LocalTree::KeepCores()
{
	for (size_t i = 0; i < m_shapes.size(); i++)
	{
		for (size_t c = 0; c < m_shapes[i].cores.size(); c++)
		{
			const Core &core = m_shapes[i].cores[c];
			if (!Stands(core))
				continue;
			Kept kept = { int(i), int(c), -1, {}, false };
			bool whole = true;
			for (int leaf : core.leaves)
			{
				for (int s = leaves[leaf].first; s < leaves[leaf].first + leaves[leaf].count; s++)
				{
					// [Doruk-Aksoy] Two that touch have a vertex between them, which goes with one alone.
					whole = whole && (vertices[segs[s].v1].own || m_homeCore[segs[s].v1] == core.serial);
					if (segs[s].partner >= 0 && m_coreLeaf[segs[segs[s].partner].leaf] != core.serial)
						kept.open.push_back(s);
				}
			}
			if (!whole)
				continue;
			m_keptAt[core.nodes[0]] = int(m_kept.size());
			m_kept.push_back(std::move(kept));
		}
	}
}

LocalTree::Outline LocalTree::WholeWorld()
{
	return { Corner{ Point{ -kWorldEdge, -kWorldEdge }, -1 }, Corner{ Point{ -kWorldEdge, kWorldEdge }, -1 },
		Corner{ Point{ kWorldEdge, kWorldEdge }, -1 }, Corner{ Point{ kWorldEdge, -kWorldEdge }, -1 } };
}

bool LocalTree::RebuildOnce(const std::vector<TreeMove> &moves)
{
	// [Doruk-Aksoy] Only the walls of this try say how far its areas may be off.
	for (std::pair<const int, Balance> &b : m_balance)
		b.second.walls = 0;
	const MapModel &model = *m_model;
	TreeChange &change = *m_change;
	std::vector<std::vector<Point>> swept;
	for (const Shape &shape : m_shapes)
		swept.push_back(shape.hull);
	for (const TreeMove &m : moves)
	{
		if (m_moving[m.line] == 2)
			continue;
		const Segment now = model.SegmentOf(m.line);
		std::vector<Point> points = { m.was.a, m.was.b, now.a, now.b };
		points.insert(points.end(), m.over.begin(), m.over.end());
		swept.push_back(SweptHull(points));
	}
	m_movedUnder.assign(nodes.size(), 0);
	for (const TreeLeaf &leaf : leaves)
	{
		int moved = 0;
		for (int i = leaf.first; i < leaf.first + leaf.count; i++)
			moved += segs[i].line >= 0 && size_t(segs[i].line) < m_moving.size() && m_moving[segs[i].line] != 0;
		for (int up = moved > 0 ? leaf.up : -1; up >= 0; up = nodes[up / 2].up)
			m_movedUnder[up / 2] += moved;
	}
	KeepCores();
	Descend(root, -1, WholeWorld(), swept);
	change.cells = int(m_cells.size());
	OpenNeighbours();
	const size_t neighbours = m_work.size();
	std::vector<int> had;
	for (size_t w = 0; w < neighbours; w++)
		had.push_back(leaves[m_work[w].leaf].count);
	for (size_t w = 0; w < neighbours; w++)
		CountLeaf(m_work[w].leaf, -1);
	for (const Cell &cell : m_cells)
	{
		for (int leaf : cell.leaves)
			CountLeaf(leaf, -1);
	}
	// [Doruk-Aksoy] Only now, since the leaves that go are measured as they were.
	for (const TreeMove &m : moves)
	{
		const ModelLine &l = model.lines[m.line];
		for (int v : { l.v1, l.v2 })
		{
			vertices[v].at = model.vertices[v];
			Touch(change.vertices, m_vertexMark, v);
		}
	}
	std::vector<std::vector<int>> lines;
	CollectLines(moves, lines);
	Release();
	MoveCores();
	for (size_t i = 0; i < m_cells.size(); i++)
	{
		ShapeList here;
		for (size_t s = 0; s < m_shapes.size(); s++)
		{
			if (!Beside(m_cells[i].outline, m_shapes[s].now))
				here.push_back(int(s));
		}
		m_building = int(i);
		m_cells[i].child = BuildApart(m_cells[i].outline, PiecesIn(m_cells[i].outline, lines[i]), here, m_cells[i].up, 0);
	}
	for (Kept &kept : m_kept)
	{
		if (!kept.placed)
			DropCore(kept);
	}
	change.cores.clear();
	for (Cell &cell : m_cells)
	{
		TreePart part = { cell.child, cell.up, change.tries, std::move(cell.nodes), std::move(cell.leaves) };
		for (int k : cell.cores)
		{
			const Core &core = m_shapes[m_kept[k].shape].cores[m_kept[k].core];
			if (!m_kept[k].placed)
				continue;
			part.keptNodes.insert(part.keptNodes.end(), core.nodes.begin(), core.nodes.end());
			part.keptLeaves.insert(part.keptLeaves.end(), core.leaves.begin(), core.leaves.end());
			change.cores.push_back(TreeCore{ core.nodes, core.leaves, m_shapes[m_kept[k].shape].turned });
		}
		change.parts.push_back(std::move(part));
	}
	if (!m_full)
	{
		Stitch();
		Fold();
		Pair();
		NameSectors();
		Emit();
	}
	if (!m_full)
	{
		for (const Work &work : m_work)
			CountLeaf(work.leaf, 1);
		Settle();
		for (size_t w = 0; w < neighbours; w++)
			Widen(leaves[m_work[w].leaf].up, LeafBox(m_work[w].leaf), leaves[m_work[w].leaf].count - had[w]);
		TakeCores();
	}
	// [Doruk-Aksoy] Vertices nothing starts at any more, and those made for an edge that came to nothing.
	for (int v : m_loose)
	{
		if (vertices[v].uses > 0 || vertices[v].own || vertices[v].uses < 0)
			continue;
		vertices[v].uses = -1;
		m_freeVertices.push_back(v);
		Touch(change.vertices, m_vertexMark, v);
	}
	m_cells.clear();
	m_kept.clear();
	m_keptAt.clear();
	m_made.clear();
	m_work.clear();
	m_workOf.clear();
	for (int v : m_offers)
	{
		m_places[m_offered[v].first] = -1;
		m_offered[v] = std::make_pair(-1, -1);
	}
	m_offers.clear();
	m_newNodes.clear();
	m_loose.clear();
	m_along.clear();
	return !m_full;
}

TreeFaults ComputeTreeFaults(const LocalTree &tree, const MapModel &model)
{
	TreeFaults faults;
	std::vector<double> covered(model.sectorCount), enclosed(model.sectorCount), around(model.sectorCount);
	std::vector<int> stack(1, tree.root);
	while (!stack.empty())
	{
		const int at = stack.back();
		stack.pop_back();
		const TreeNode &n = tree.nodes[at];
		for (int c = 0; c < 2; c++)
		{
			if (n.child[c] >= 0)
			{
				const TreeNode &under = tree.nodes[n.child[c]];
				if (under.up != at * 2 + c || !Holds(n.box[c], under.box[0]) || !Holds(n.box[c], under.box[1]))
					faults.links++;
				stack.push_back(n.child[c]);
				continue;
			}
			const TreeLeaf &leaf = tree.leaves[~n.child[c]];
			faults.leaves++;
			faults.segs += leaf.count;
			bool open = false, bent = false, astray = leaf.up != at * 2 + c;
			double area = 0;
			for (int i = 0; i < leaf.count; i++)
			{
				const int s = leaf.first + i;
				const TreeSeg &seg = tree.segs[s], &next = tree.segs[leaf.first + (i + 1) % leaf.count];
				const Point &a = tree.vertices[seg.v1].at, &b = tree.vertices[seg.v2].at, &d = tree.vertices[next.v2].at;
				open = open || seg.v2 != next.v1;
				bent = bent || Turn(a, b, d) > Length(a, d) / 32;
				astray = astray || seg.leaf != ~n.child[c] || !Holds(n.box[c], Box{ a.x, a.x, a.y, a.y });
				area += Swept(a, b);
				astray = astray || (seg.line >= 0 && model.lines[seg.line].gone);
				const bool wantsOne = seg.line < 0 || TwoSided(model.lines[seg.line]);
				if (seg.partner < 0)
					faults.alone += wantsOne && !Scrap(a, b, seg.line);
				else if (tree.segs[seg.partner].partner != s || tree.segs[seg.partner].v1 != seg.v2 || tree.segs[seg.partner].v2 != seg.v1)
					faults.partners++;
			}
			faults.open += open;
			faults.bent += bent;
			faults.links += astray;
			covered[leaf.sector] += area;
		}
	}
	for (const ModelLine &l : model.lines)
	{
		const Point &a = model.vertices[l.v1], &b = model.vertices[l.v2];
		const double area = Swept(a, b);
		if (l.front >= 0 && !l.loose && !l.gone)
		{
			enclosed[l.front] += area;
			around[l.front] += Length(a, b);
		}
		if (l.back >= 0 && !l.loose && !l.gone)
		{
			enclosed[l.back] -= area;
			around[l.back] += Length(a, b);
		}
	}
	for (size_t s = 0; s < covered.size(); s++)
	{
		const double off = std::fabs(covered[s] - enclosed[s]);
		faults.worst = std::max(faults.worst, off);
		faults.areas += off > 1 + around[s] / 64;
	}
	return faults;
}

LocalTree ComputeEmptyTree(const MapModel &model, const TreeRoom &room)
{
	LocalTree tree;
	const TreeVertex spareVertex = { Point{ 0, 0 }, 0, false };
	const TreeNode spareNode = { 0, 0, 0, 1, { ~0, ~1 }, -1, 0, { kNoBox, kNoBox } };
	tree.vertices.assign(room.vertices, spareVertex);
	tree.segs.assign(room.segs, TreeSeg{ 0, 0, -1, 0, -1, 0 });
	tree.leaves.assign(room.leaves, TreeLeaf{ 0, 0, 0, 0, -1 });
	tree.nodes.assign(room.nodes, spareNode);
	double middle = 0;
	for (size_t i = 0; i < model.vertices.size(); i++)
	{
		tree.vertices[i].at = model.vertices[i];
		middle += model.vertices[i].x / double(model.vertices.size());
	}
	for (int i = 0; i < room.own; i++)
		tree.vertices[i].own = true;
	tree.root = room.nodes - 1;
	tree.nodes[tree.root].x = std::floor(middle);
	tree.Adopt();
	return tree;
}

std::vector<TakenLine> ComputeTakenLines(const MapModel &model)
{
	std::vector<TakenLine> taken;
	for (size_t i = 0; i < model.lines.size(); i++)
		taken.push_back(TakenLine{ model.lines[i].v1, model.lines[i].v2, model.Live(int(i)), model.lines[i].front, model.lines[i].back });
	return taken;
}

std::vector<TreeMove> ComputeTreeMoves(const MapModel &model, const std::vector<Point> &taken, const std::vector<TakenLine> &takenLines, const std::vector<int> &touched)
{
	const auto had = [&](int line) { return size_t(line) < takenLines.size() && takenLines[line].live; };
	std::map<int, std::vector<Point>> found;
	for (int v : touched)
	{
		for (int line : model.LinesAtVertex(v))
			found[line];
	}
	for (const Change &c : model.changes)
	{
		if (c.kind == Change::kSplit || c.kind == Change::kJoin)
			found[c.line];
		// [Doruk-Aksoy] A sector's walls each reach for one corner of it, so between them they cover it all.
		std::vector<Point> corner;
		for (size_t i = 0; i < c.lines.size() && corner.empty(); i++)
		{
			if (c.kind == Change::kSector)
				corner.push_back(model.vertices[c.vertices[0]]);
			else if (c.kind == Change::kRemove && had(c.lines[i]))
				corner.push_back(taken[takenLines[c.lines[i]].v1]);
			else if (c.kind == Change::kDig)
				corner.push_back(model.SegmentOf(c.lines[i]).a);
			else if (c.kind == Change::kSplit)
				corner = found[c.line];
		}
		for (int line : c.lines)
			found[line].insert(found[line].end(), corner.begin(), corner.end());
		// [Doruk-Aksoy] What a wall that came and went in between was to cover is left to one beside it.
		const auto moves = [&](int line) { return model.Live(line) || had(line); };
		const std::vector<int>::const_iterator heir = c.kind == Change::kJoin ? c.lines.begin() : std::find_if(c.lines.begin(), c.lines.end(), moves);
		for (int line : heir != c.lines.end() ? c.lines : std::vector<int>())
		{
			if (moves(line))
				continue;
			const Segment s = model.SegmentOf(line);
			std::vector<Point> &over = found[c.kind == Change::kJoin ? c.line : *heir];
			over.insert(over.end(), { s.a, s.b });
			over.insert(over.end(), found[line].begin(), found[line].end());
		}
	}
	std::vector<TreeMove> moves;
	for (const auto &f : found)
	{
		const int line = f.first;
		const bool live = model.Live(line);
		if (live && !had(line))
			moves.push_back(TreeMove{ line, model.SegmentOf(line), true, false, f.second });
		else if (had(line))
			moves.push_back(TreeMove{ line, Segment{ taken[takenLines[line].v1], taken[takenLines[line].v2] }, false, !live, f.second, takenLines[line].front, takenLines[line].back });
	}
	return moves;
}

std::vector<TreeMove> ComputeEveryLine(const MapModel &model)
{
	std::vector<TreeMove> moves;
	for (size_t i = 0; i < model.lines.size(); i++)
	{
		if (model.Live(int(i)))
			moves.push_back(TreeMove{ int(i), model.SegmentOf(int(i)), true });
	}
	return moves;
}

}} // namespace zx::leveledit
