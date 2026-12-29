// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/wallorder_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace zx { namespace hwrender {

double ComputeWallSide(const WallLine &w, double x, double y)
{
	const double dx = (double)w.x2 - w.x1, dy = (double)w.y2 - w.y1, len = std::sqrt(dx * dx + dy * dy);
	return len > 0.0 ? ((x - w.x1) * dy - (y - w.y1) * dx) / len : 0.0;
}

typedef WallOrderScratch::Draw Draw;
typedef WallOrderScratch::Seen Seen;

// [Doruk-Aksoy] A wall as the eye sees it, false for one seen edge on, which covers nothing.
static bool SeeWall(const WallLine &w, float eyeX, float eyeY, Seen &out)
{
	const double eye = ComputeWallSide(w, eyeX, eyeY);
	if (eye <= kWallOnLine && eye >= -kWallOnLine) return false;
	double ax = (double)w.x1 - eyeX, ay = (double)w.y1 - eyeY, bx = (double)w.x2 - eyeX, by = (double)w.y2 - eyeY;
	if (ax * by - ay * bx < 0.0) { std::swap(ax, bx); std::swap(ay, by); }
	const double dx = bx - ax, dy = by - ay, sq = dx * dx + dy * dy, len = std::sqrt(sq);
	const double along = std::min(1.0, std::max(0.0, -(ax * dx + ay * dy) / sq));
	out.x1 = ax; out.y1 = ay; out.x2 = bx; out.y2 = by;
	// [Doruk-Aksoy] With its ends turned so, the eye is always on the side this normal points to.
	out.nx = -dy / len; out.ny = dx / len;
	out.d = std::fabs(eye);
	out.dist1 = std::sqrt(ax * ax + ay * ay); out.dist2 = std::sqrt(bx * bx + by * by);
	out.nearest = std::sqrt((ax + dx * along) * (ax + dx * along) + (ay + dy * along) * (ay + dy * along));
	out.ax = ax / out.dist1; out.ay = ay / out.dist1; out.bx = bx / out.dist2; out.by = by / out.dist2;
	return true;
}

// [Doruk-Aksoy] How far a point is inside each edge of what the wall covers.
static double InsideA(const Seen &w, double x, double y) { return w.ax * y - w.ay * x; }
static double InsideB(const Seen &w, double x, double y) { return x * w.by - y * w.bx; }
static double SideOf(const Seen &w, double x, double y) { return x * w.nx + y * w.ny + w.d; }

// [Doruk-Aksoy] Whether a draw that is no wall goes before the wall (-1), after it (1), or either way as neither covers the other (0).
static int PlaceDraw(const Seen &w, const Draw &d)
{
	const double a = InsideA(w, d.x, d.y), b = InsideB(w, d.x, d.y);
	if (a < -d.reach || b < -d.reach) return 0;
	// [Doruk-Aksoy] Reaching in past an end of the wall, it goes by whether it is nearer than that end, as the wall's line says nothing out there.
	if (a < 0.0 || b < 0.0)
	{
		const double end = a < b ? w.dist1 : w.dist2;
		return d.x * d.x + d.y * d.y < end * end ? 1 : -1;
	}
	return SideOf(w, d.x, d.y) < -kWallOnLine ? -1 : 1;
}

// [Doruk-Aksoy] The side of w's line that other is on, -1 beyond and 1 near, 0 along it, or 2 when it reaches past it on both sides.
static int SideOfLine(const Seen &w, const Seen &other)
{
	const double a = SideOf(w, other.x1, other.y1), b = SideOf(w, other.x2, other.y2), lo = std::min(a, b), hi = std::max(a, b);
	if (hi <= kWallOnLine) return lo >= -kWallOnLine ? 0 : -1;
	return lo >= -kWallOnLine ? 1 : 2;
}

// [Doruk-Aksoy] Whether `other` lies wholly outside one edge of what w covers.
static bool Outside(const Seen &w, const Seen &other)
{
	return std::max(InsideA(w, other.x1, other.y1), InsideA(w, other.x2, other.y2)) <= kWallOnLine ||
		std::max(InsideB(w, other.x1, other.y1), InsideB(w, other.x2, other.y2)) <= kWallOnLine;
}

// [Doruk-Aksoy] PlaceDraw for `other` a wall: by whichever line leaves the other wall whole, or by other's centre when they cross like an X.
static int PlaceWall(const Seen &w, const Seen &other)
{
	if (Outside(w, other) || Outside(other, w)) return 0;
	const int side = SideOfLine(w, other);
	if (side != 2) return side;
	const int back = SideOfLine(other, w);
	if (back != 2) return -back;
	return SideOf(w, (other.x1 + other.x2) / 2, (other.y1 + other.y2) / 2) < 0.0 ? -1 : 1;
}

// [Doruk-Aksoy] Whether draw i goes before draw k (-1), after it (1) or either way (0), i being earlier in the list and one of them a wall.
static int Place(const WallOrderScratch &s, unsigned i, unsigned k)
{
	const Draw &a = s.draws[i], &b = s.draws[k];
	if (b.wall < 0) return -PlaceDraw(s.seen[a.wall], b);
	return a.wall < 0 ? PlaceDraw(s.seen[b.wall], a) : -PlaceWall(s.seen[a.wall], s.seen[b.wall]);
}

// [Doruk-Aksoy] Lists in covered the spots of [from, to) that w may cover or be covered by and that are on `side` of its line (-1 beyond, 1 near, 0 for either) or reach past its ends, a little widely for the floats and without a branch, as most are not.
static unsigned Weed(const Seen &w, float side, const std::vector<WallOrderScratch::Spot> &spots, size_t from, size_t to, unsigned *covered)
{
	const float ax = (float)w.ax, ay = (float)w.ay, bx = (float)w.bx, by = (float)w.by;
	unsigned n = 0;
	for (size_t k = from; k < to; k++)
	{
		const WallOrderScratch::Spot &t = spots[k];
		covered[n] = (unsigned)k;
		n += (unsigned)(ax * t.y - ay * t.x + t.reach >= -0.1f) & (unsigned)(t.x * by - t.y * bx + t.reach >= -0.1f);
	}
	const float nx = side * (float)w.nx, ny = side * (float)w.ny, d = side * (float)w.d;
	unsigned kept = 0;
	for (unsigned c = 0; c < n; c++)
	{
		const WallOrderScratch::Spot &t = spots[covered[c]];
		covered[kept] = t.at;
		kept += (unsigned)(nx * t.x + ny * t.y + d >= -0.1f) | (unsigned)(ax * t.y - ay * t.x <= 0.1f) | (unsigned)(t.x * by - t.y * bx <= 0.1f);
	}
	return kept;
}

// [Doruk-Aksoy] Notes for each draw of the run [first, last) the later draws that go before it.
static void FindMisplaced(WallOrderScratch &s, unsigned first, unsigned last)
{
	double rise = 0.0, dip = 0.0;
	s.others.clear(); s.walls.clear();
	for (unsigned i = first; i < last; i++)
	{
		const Draw &d = s.draws[i];
		const double height = d.dist - (d.x * d.x + d.y * d.y);
		rise = std::max(rise, height); dip = std::max(dip, -height);
		(d.wall < 0 ? s.others : s.walls).push_back({ (float)d.x, (float)d.y, (float)d.reach, (float)d.dist, i });
	}
	s.covered.resize(last - first + 1);
	const auto note = [&](unsigned early, unsigned late) {
		s.needs.push_back({ late, s.draws[early].need });
		s.draws[early].need = (int)s.needs.size() - 1;
	};
	size_t other = 0;
	for (size_t p = 0; p < s.walls.size(); p++)
	{
		const unsigned at = s.walls[p].at;
		const double reach = s.draws[at].reach;
		const Seen &w = s.seen[s.draws[at].wall];
		// [Doruk-Aksoy] What it covers is no nearer than its nearest point and what covers it no farther than its farthest, so only draws between those can be out of order with it.
		const double farthest = std::max(w.dist1, w.dist2);
		while (other < s.others.size() && s.others[other].at < at) other++;
		size_t lo = other, hi = other;
		while (hi < s.others.size() && s.others[hi].dist >= w.nearest * w.nearest - dip) hi++;
		while (lo > 0 && s.others[lo - 1].dist <= farthest * farthest + rise) lo--;
		// [Doruk-Aksoy] Only a nearer draw beyond the wall or a farther one before it is out of order.
		for (unsigned c = 0, n = Weed(w, 1.f, s.others, lo, other, s.covered.data()); c < n; c++)
			if (Place(s, s.covered[c], at) > 0) note(s.covered[c], at);
		for (unsigned c = 0, n = Weed(w, -1.f, s.others, other, hi, s.covered.data()); c < n; c++)
			if (Place(s, at, s.covered[c]) > 0) note(at, s.covered[c]);
		// [Doruk-Aksoy] A wall's centre may be half its length nearer or farther than what of it counts, so two walls are met by the longer one's search, which goes that much wider.
		const double from = std::max(0.0, w.nearest - reach), to = farthest + reach;
		lo = hi = p;
		while (hi < s.walls.size() && s.walls[hi].dist >= from * from - dip) hi++;
		while (lo > 0 && s.walls[lo - 1].dist <= to * to + rise) lo--;
		for (unsigned c = 0, n = Weed(w, 0.f, s.walls, lo, hi, s.covered.data()); c < n; c++)
		{
			const unsigned k = s.covered[c];
			if (s.draws[k].reach > reach || (s.draws[k].reach == reach && k <= at)) continue;
			if (Place(s, std::min(at, k), std::max(at, k)) > 0) note(std::min(at, k), std::max(at, k));
		}
	}
}

// [Doruk-Aksoy] Draw i put out after everything that goes before it, all listed ahead of it being out already.
static void PutOut(WallOrderScratch &s, unsigned i, std::vector<unsigned> &order)
{
	const auto wait = [&](unsigned k) {
		// [Doruk-Aksoy] One pulled ahead of its place has to look back to where the list has got to, a draw at the walls there and a wall at every draw.
		const auto past = [](const std::vector<WallOrderScratch::Spot> &spots, unsigned at) {
			return (size_t)(std::upper_bound(spots.begin(), spots.end(), at, [](unsigned a, const WallOrderScratch::Spot &t) { return a < t.at; }) - spots.begin());
		};
		const size_t behind = s.behind.size();
		if (k != i && s.draws[k].wall >= 0)
		{
			const size_t from = past(s.others, i), to = past(s.others, k);
			s.behind.resize(behind + to - from + 1);
			s.behind.resize(behind + Weed(s.seen[s.draws[k].wall], -1.f, s.others, from, to, &s.behind[behind]));
		}
		s.draws[k].state = WallOrderScratch::kWaiting;
		s.stack.push_back({ k, k != i ? past(s.walls, i) : s.walls.size(), behind, behind });
	};
	s.stack.clear(); s.behind.clear();
	wait(i);
	while (!s.stack.empty())
	{
		// [Doruk-Aksoy] A stack of its own rather than a call per draw, as one can wait on hundreds.
		WallOrderScratch::Wait &top = s.stack.back();
		const unsigned k = top.draw;
		unsigned pull = k;
		const auto goesBefore = [&](unsigned at) { return s.draws[at].state == WallOrderScratch::kListed && Place(s, at, k) < 0; };
		for (; pull == k && top.wall < s.walls.size() && s.walls[top.wall].at < k; top.wall++)
			if (goesBefore(s.walls[top.wall].at)) pull = s.walls[top.wall].at;
		for (; pull == k && top.other < s.behind.size(); top.other++)
			if (goesBefore(s.behind[top.other])) pull = s.behind[top.other];
		while (pull == k && s.draws[k].need >= 0)
		{
			const WallOrderScratch::Need n = s.needs[s.draws[k].need];
			s.draws[k].need = n.next;
			// [Doruk-Aksoy] One already waiting closes a ring of draws each before the next, which stays as distance has it.
			if (s.draws[n.draw].state == WallOrderScratch::kListed) pull = n.draw;
		}
		if (pull != k) { wait(pull); continue; }
		s.draws[k].state = WallOrderScratch::kOut;
		order.push_back(k);
		s.behind.resize(top.behind);
		s.stack.pop_back();
	}
}

void ComputeWallOrder(const std::vector<WallOrderItem> &items, float eyeX, float eyeY, std::vector<unsigned> &order, WallOrderScratch &s)
{
	const unsigned n = (unsigned)items.size();
	order.clear();
	s.draws.resize(n);
	s.seen.clear();
	s.needs.clear();
	for (unsigned i = 0; i < n; i++)
	{
		const WallOrderItem &it = items[i];
		s.draws[i] = { (double)it.x - eyeX, (double)it.y - eyeY, it.dist, it.reach, -1, -1, it.overlay ? WallOrderScratch::kOut : WallOrderScratch::kListed };
		Seen w;
		if (it.wall == NULL || !SeeWall(*it.wall, eyeX, eyeY, w)) continue;
		s.draws[i].wall = (int)s.seen.size();
		s.seen.push_back(w);
	}
	for (unsigned i = 0, end; i < n; i = end)
	{
		for (end = i + 1; end < n && items[end].run == items[i].run; ) end++;
		FindMisplaced(s, i, end);
		for (unsigned k = i; k < end; k++)
			if (s.draws[k].state == WallOrderScratch::kListed) PutOut(s, k, order);
		// [Doruk-Aksoy] A weapon last, over every wall.
		for (unsigned k = i; k < end; k++)
			if (items[k].overlay) order.push_back(k);
	}
}

} }   // namespace zx::hwrender
