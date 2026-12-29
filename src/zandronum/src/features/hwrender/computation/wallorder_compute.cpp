// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/wallorder_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numeric>
#include <vector>

#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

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

// [Doruk-Aksoy] Whether a line from one point to another lies wholly outside what the wall covers: past either edge, or with all of that on one side of it, as when it passes behind the eye and so reaches over both edges at once.
static bool Outside(const Seen &w, double x1, double y1, double x2, double y2)
{
	const double dx = x2 - x1, dy = y2 - y1, eye = dy * x1 - dx * y1, a = dx * w.ay - dy * w.ax, b = dx * w.by - dy * w.bx;
	return std::max(InsideA(w, x1, y1), InsideA(w, x2, y2)) <= kWallOnLine || std::max(InsideB(w, x1, y1), InsideB(w, x2, y2)) <= kWallOnLine ||
		(eye >= 0.0 && a >= 0.0 && b >= 0.0) || (eye <= 0.0 && a <= 0.0 && b <= 0.0);
}

// [Doruk-Aksoy] PlaceDraw for a sprite standing on a line: by whichever of the two lines leaves the other whole, or by the sprite's centre when it crosses the wall uncut.
static int PlaceLined(const Seen &w, const Draw &d)
{
	// [Doruk-Aksoy] Its line, not its reach all round, says whether it is covered, since every pair set in order for nothing can close a ring.
	if (Outside(w, d.x - d.ex, d.y - d.ey, d.x + d.ex, d.y + d.ey)) return 0;
	const double s = SideOf(w, d.x, d.y), e = std::fabs(d.ex * w.nx + d.ey * w.ny);
	if (s - e >= -kWallOnLine) return 1;
	if (s + e <= kWallOnLine) return -1;
	const double p1 = d.ex * (w.y1 - d.y) - d.ey * (w.x1 - d.x), p2 = d.ex * (w.y2 - d.y) - d.ey * (w.x2 - d.x);
	if ((p1 > 0.0) == (p2 > 0.0)) return (p1 > 0.0) == (d.ey * d.x - d.ex * d.y > 0.0) ? -1 : 1;
	return s < 0.0 ? -1 : 1;
}

// [Doruk-Aksoy] Whether a draw that is no wall goes before the wall (-1), after it (1), or either way as neither covers the other (0).
static int PlaceDraw(const Seen &w, const Draw &d)
{
	const double a = InsideA(w, d.x, d.y), b = InsideB(w, d.x, d.y);
	if (a < -d.reach || b < -d.reach) return 0;
	if (d.ex != 0.0 || d.ey != 0.0) return PlaceLined(w, d);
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

// [Doruk-Aksoy] PlaceDraw for `other` a wall: by whichever line leaves the other wall whole, or by other's centre when they cross like an X.
static int PlaceWall(const Seen &w, const Seen &other)
{
	if (Outside(w, other.x1, other.y1, other.x2, other.y2)) return 0;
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

typedef WallOrderScratch::Spots Spots;
typedef WallOrderScratch::Stretch Stretch;

// [Doruk-Aksoy] Moves a stretch to the distances from `most` down to `least` of a list, farthest first.
static void Slide(const std::vector<float> &dist, size_t count, double most, double least, Stretch &s)
{
	const float far = (float)most, close = (float)least;
	while (s.lo > 0 && dist[s.lo - 1] <= far) s.lo--;
	while (s.lo < count && dist[s.lo] > far) s.lo++;
	while (s.hi > 0 && dist[s.hi - 1] < close) s.hi--;
	while (s.hi < count && dist[s.hi] >= close) s.hi++;
}

// [Doruk-Aksoy] Slides to what the wall may cover or be covered by, no nearer than its nearest point nor farther than its farthest, give or take a reach.
static void SlideTo(const Seen &w, double reach, Spots &p)
{
	const double from = std::max(0.0, w.nearest - reach), to = std::max(w.dist1, w.dist2) + reach;
	Slide(p.dist, p.count, to * to + p.rise, from * from - p.dip, p.near);
}

// [Doruk-Aksoy] Lists the spots of [from, to) that w may cover or be covered by and that are on `side` of its line (-1 beyond, 1 near, 0 for either) or reach past its ends, a little widely for the floats; `found` has room for three more.
static unsigned Weed(const Seen &w, float side, const Spots &p, size_t from, size_t to, unsigned *found)
{
	const float ax = (float)w.ax, ay = (float)w.ay, bx = (float)w.bx, by = (float)w.by;
	const float nx = side * (float)w.nx, ny = side * (float)w.ny, d = side * (float)w.d;
	unsigned n = 0;
	size_t k = from;
	if (from >= to) return 0;
#if defined(__SSE2__) || defined(_M_X64)
	const auto all = [](float f) { return _mm_set1_ps(f); };
	const __m128 axs = all(ax), ays = all(ay), bxs = all(bx), bys = all(by), nxs = all(nx), nys = all(ny), ds = all(d), least = all(-0.1f), most = all(0.1f);
	for (; k + 4 <= to; k += 4)
	{
		const __m128 x = _mm_loadu_ps(&p.x[k]), y = _mm_loadu_ps(&p.y[k]), reach = _mm_loadu_ps(&p.reach[k]);
		const __m128 a = _mm_sub_ps(_mm_mul_ps(axs, y), _mm_mul_ps(ays, x)), b = _mm_sub_ps(_mm_mul_ps(x, bys), _mm_mul_ps(y, bxs));
		const __m128 covered = _mm_and_ps(_mm_cmpge_ps(_mm_add_ps(a, reach), least), _mm_cmpge_ps(_mm_add_ps(b, reach), least));
		const __m128 sided = _mm_cmpge_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(nxs, x), _mm_mul_ps(nys, y)), ds), least);
		const unsigned hit = (unsigned)_mm_movemask_ps(_mm_and_ps(covered, _mm_or_ps(sided, _mm_or_ps(_mm_cmple_ps(a, most), _mm_cmple_ps(b, most)))));
		if (hit == 0) continue;
		for (unsigned q = 0; q < 4; q++) { found[n] = p.at[k + q]; n += hit >> q & 1u; }
	}
#endif
	for (; k < to; k++)
	{
		const float a = ax * p.y[k] - ay * p.x[k], b = p.x[k] * by - p.y[k] * bx, reach = p.reach[k];
		found[n] = p.at[k];
		n += (unsigned)(a + reach >= -0.1f) & (unsigned)(b + reach >= -0.1f) & ((unsigned)(nx * p.x[k] + ny * p.y[k] + d >= -0.1f) | (unsigned)(a <= 0.1f) | (unsigned)(b <= 0.1f));
	}
	return n;
}

// [Doruk-Aksoy] Weed over a stretch of the sprites and one of the pieces, listed together as the draws are.
static unsigned WeedBoth(const WallOrderScratch &s, const Seen &w, float side, size_t from, size_t to, size_t partFrom, size_t partTo, unsigned *found)
{
	const unsigned n = Weed(w, side, s.others, from, to, found), all = n + Weed(w, side, s.parts, partFrom, partTo, found + n);
	if (all > n) std::inplace_merge(found, found + n, found + all);
	return all;
}

// [Doruk-Aksoy] Packs the draws for the searches, those the order calls `items` or more being pieces.
static void PackDraws(WallOrderScratch &s, unsigned items)
{
	const size_t n = s.draws.size();
	for (Spots *p : { &s.others, &s.parts, &s.walls })
	{
		for (std::vector<float> *column : { &p->x, &p->y, &p->reach, &p->dist }) if (column->size() < n) column->resize(n);
		if (p->at.size() < n) p->at.resize(n);
		p->count = p->after = 0;
		p->rise = p->dip = p->widest = 0.0;
		p->near = Stretch();
	}
	s.ahead.resize(n);
	for (unsigned i = 0; i < n; i++)
	{
		const Draw &d = s.draws[i];
		s.ahead[i] = { (unsigned)s.others.count, (unsigned)s.parts.count, (unsigned)s.walls.count };
		Spots &p = d.wall >= 0 ? s.walls : d.out >= items ? s.parts : s.others;
		const double height = d.dist - (d.x * d.x + d.y * d.y);
		p.rise = std::max(p.rise, height); p.dip = std::max(p.dip, -height); p.widest = std::max(p.widest, (double)d.reach);
		p.x[p.count] = (float)d.x; p.y[p.count] = (float)d.y; p.reach[p.count] = d.reach; p.dist[p.count] = d.dist; p.at[p.count] = i;
		p.count++;
	}
	s.covered.resize(n + 6);
	s.nextWall.resize(s.walls.count + 1);
	std::iota(s.nextWall.begin(), s.nextWall.end(), 0u);
}

// [Doruk-Aksoy] Notes for each draw the later draws that go before it, the last one noted being the first PutOut comes to.
static void FindMisplaced(WallOrderScratch &s)
{
	const auto note = [&](unsigned early, unsigned late) {
		s.needs.push_back({ late, s.draws[early].need });
		s.draws[early].need = (int)s.needs.size() - 1;
	};
	unsigned *const covered = s.covered.data();
	for (size_t p = 0; p < s.walls.count; p++)
	{
		const unsigned at = s.walls.at[p];
		const float reach = s.draws[at].reach;
		const Seen &w = s.seen[s.draws[at].wall];
		for (Spots *q : { &s.others, &s.parts })
		{
			if (q->count == 0) continue;
			SlideTo(w, q->widest, *q);
			while (q->after < q->count && q->at[q->after] < at) q->after++;
		}
		// [Doruk-Aksoy] Only a nearer draw beyond the wall or a farther one before it is out of order.
		for (unsigned c = 0, n = WeedBoth(s, w, 1.f, s.others.near.lo, s.others.after, s.parts.near.lo, s.parts.after, covered); c < n; c++)
			if (Place(s, covered[c], at) > 0) note(covered[c], at);
		// [Doruk-Aksoy] Noted nearest first, so that they come out farthest first.
		for (unsigned c = WeedBoth(s, w, -1.f, s.others.after, s.others.near.hi, s.parts.after, s.parts.near.hi, covered); c-- > 0; )
			if (Place(s, at, covered[c]) > 0) note(at, covered[c]);
		// [Doruk-Aksoy] A wall's centre may be half its length nearer or farther than what of it counts, so two walls are met by the longer one's search, which goes that much wider.
		SlideTo(w, reach, s.walls);
		for (unsigned c = Weed(w, 0.f, s.walls, s.walls.near.lo, s.walls.near.hi, covered); c-- > 0; )
		{
			const unsigned k = covered[c];
			if (s.draws[k].reach > reach || (s.draws[k].reach == reach && k <= at)) continue;
			if (Place(s, std::min(at, k), std::max(at, k)) > 0) note(std::min(at, k), std::max(at, k));
		}
	}
}

// [Doruk-Aksoy] The first wall from the p'th on that is still listed, the links followed being shortened as walls go out by the hundred in a crowd.
static unsigned NextListed(std::vector<unsigned> &next, unsigned p)
{
	while (next[p] != p) p = next[p] = next[next[p]];
	return p;
}

// [Doruk-Aksoy] Draw i put out after everything that goes before it, all listed ahead of it being out already.
static void PutOut(WallOrderScratch &s, unsigned i, std::vector<unsigned> &order)
{
	const auto unlist = [&](unsigned k, WallOrderScratch::State state) {
		s.draws[k].state = state;
		if (s.draws[k].wall >= 0) s.nextWall[s.ahead[k].walls] = s.ahead[k].walls + 1;
	};
	// [Doruk-Aksoy] Most wait for nothing.
	if (s.draws[i].need < 0)
	{
		unlist(i, WallOrderScratch::kOut);
		order.push_back(s.draws[i].out);
		return;
	}
	const auto wait = [&](unsigned k) {
		// [Doruk-Aksoy] One pulled ahead of its place has to look back to where the list has got to, a draw at the walls there and a wall at every draw.
		const size_t behind = s.behind.size();
		const WallOrderScratch::Ahead from = s.ahead[i], to = s.ahead[k];
		if (k != i && s.draws[k].wall >= 0)
		{
			s.behind.resize(behind + (to.others - from.others) + (to.parts - from.parts) + 6);
			s.behind.resize(behind + WeedBoth(s, s.seen[s.draws[k].wall], -1.f, from.others, to.others, from.parts, to.parts, &s.behind[behind]));
		}
		unlist(k, WallOrderScratch::kWaiting);
		s.stack.push_back({ k, k != i ? from.walls : to.walls, behind, behind });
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
		for (; pull == k && (top.wall = NextListed(s.nextWall, top.wall)) < s.ahead[k].walls; top.wall++)
			if (Place(s, s.walls.at[top.wall], k) < 0) pull = s.walls.at[top.wall];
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
		unlist(k, WallOrderScratch::kOut);
		order.push_back(s.draws[k].out);
		s.behind.resize(top.behind);
		s.stack.pop_back();
	}
}

// [Doruk-Aksoy] Lists in `across` which of the sprites [from, to) reach over the wall's line, nearly always none.
static unsigned ReachOver(const Seen &w, const WallOrderScratch::Lined &l, size_t from, size_t to, unsigned *across)
{
	const float nx = (float)w.nx, ny = (float)w.ny, off = (float)w.d;
	unsigned n = 0;
	size_t k = from;
#if defined(__SSE2__) || defined(_M_X64)
	const __m128 nxs = _mm_set1_ps(nx), nys = _mm_set1_ps(ny), offs = _mm_set1_ps(off), sign = _mm_set1_ps(-0.f);
	for (; k + 4 <= to; k += 4)
	{
		const __m128 side = _mm_add_ps(_mm_add_ps(_mm_mul_ps(nxs, _mm_loadu_ps(&l.x[k])), _mm_mul_ps(nys, _mm_loadu_ps(&l.y[k]))), offs);
		const __m128 wide = _mm_add_ps(_mm_mul_ps(nxs, _mm_loadu_ps(&l.ex[k])), _mm_mul_ps(nys, _mm_loadu_ps(&l.ey[k])));
		const unsigned hit = (unsigned)_mm_movemask_ps(_mm_cmplt_ps(_mm_andnot_ps(sign, side), _mm_andnot_ps(sign, wide)));
		for (unsigned q = 0; hit >> q != 0; q++)
			if (hit >> q & 1u) across[n++] = (unsigned)k + q;
	}
#endif
	for (; k < to; k++)
		if (std::fabs(nx * l.x[k] + ny * l.y[k] + off) < std::fabs(nx * l.ex[k] + ny * l.ey[k])) across[n++] = (unsigned)k;
	return n;
}

// [Doruk-Aksoy] Lists the places where a wall crosses a sprite of the run [first, last), its walls being all of s.seen.
static void FindCuts(const std::vector<WallOrderItem> &items, unsigned first, unsigned last, float eyeX, float eyeY, WallOrderScratch &s)
{
	WallOrderScratch::Lined &l = s.lined;
	// [Doruk-Aksoy] Sized for all and filled by index, as growing six columns for each sprite cost more than the search.
	for (std::vector<float> *column : { &l.x, &l.y, &l.ex, &l.ey, &l.dist }) column->resize(last - first);
	l.item.resize(last - first);
	size_t count = 0;
	float rise = 0.f, dip = 0.f, widest = 0.f;
	for (unsigned i = first; i < last; i++)
	{
		const WallOrderItem &it = items[i];
		if (it.overlay || (it.ex == 0.f && it.ey == 0.f)) continue;
		const float x = it.x - eyeX, y = it.y - eyeY, height = it.dist - (x * x + y * y);
		rise = std::max(rise, height); dip = std::max(dip, -height); widest = std::max(widest, it.reach);
		l.x[count] = x; l.y[count] = y; l.ex[count] = it.ex; l.ey[count] = it.ey; l.dist[count] = it.dist; l.item[count] = i;
		count++;
	}
	s.covered.resize(count + 1);
	l.near = Stretch();
	for (const Seen &w : s.seen)
	{
		// [Doruk-Aksoy] What stands across it is between its nearest and farthest points, give or take the widest sprite's reach.
		const double from = std::max(0.0, w.nearest - widest), to = std::max(w.dist1, w.dist2) + widest;
		Slide(l.dist, count, to * to + rise, from * from - dip, l.near);
		const unsigned n = ReachOver(w, l, l.near.lo, l.near.hi, s.covered.data());
		for (unsigned c = 0; c < n; c++)
		{
			const unsigned k = s.covered[c];
			const double side = SideOf(w, l.x[k], l.y[k]), across = l.ex[k] * w.nx + l.ey[k] * w.ny;
			if (std::fabs(across) - std::fabs(side) <= kWallOnLine) continue;
			// [Doruk-Aksoy] Where along the sprite it meets the wall's line, -1 to 1, and whether the wall itself is there.
			const double at = -side / across, x = l.x[k] + at * l.ex[k], y = l.y[k] + at * l.ey[k];
			if ((x - w.x1) * w.ny - (y - w.y1) * w.nx < -kWallOnLine || (w.x2 - x) * w.ny - (w.y2 - y) * w.nx < -kWallOnLine) continue;
			s.cuts.push_back({ l.item[k], (float)(0.5 + 0.5 * at) });
		}
	}
	std::sort(s.cuts.begin(), s.cuts.end(), [](const WallOrderScratch::Cut &a, const WallOrderScratch::Cut &b) { return a.item != b.item ? a.item < b.item : a.at < b.at; });
}

// [Doruk-Aksoy] Lists the pieces the cuts [first, last) make of draw d.
static void CutDraw(WallOrderScratch &s, const Draw &d, size_t first, size_t last, unsigned items, std::vector<WallPiece> &pieces)
{
	const double length = 2.0 * std::hypot(d.ex, d.ey);
	float from = 0.f;
	for (size_t k = first; k <= last; k++)
	{
		const float to = k < last ? s.cuts[k].at : 1.f;
		// [Doruk-Aksoy] Two walls meeting the sprite at one place, as a pool's joined faces do, cut it once.
		if (k < last && (to - from) * length <= kWallOnLine) continue;
		const double mid = (double)from + to - 1.0;
		const float part = to - from;
		s.draws.push_back({ d.x + mid * d.ex, d.y + mid * d.ey, d.dist, d.reach * part, d.ex * part, d.ey * part, -1, -1, d.state, items + (unsigned)pieces.size() });
		pieces.push_back({ d.out, from, to });
		from = to;
	}
}

void ComputeWallOrder(const std::vector<WallOrderItem> &items, float eyeX, float eyeY, size_t pieceLimit, std::vector<unsigned> &order, std::vector<WallPiece> &pieces, WallOrderScratch &s)
{
	const unsigned n = (unsigned)items.size();
	order.clear();
	pieces.clear();
	s.wallOf.resize(n);
	for (unsigned i = 0, end; i < n; i = end)
	{
		s.draws.clear(); s.seen.clear(); s.needs.clear(); s.cuts.clear(); s.overlays.clear();
		for (end = i; end < n && items[end].run == items[i].run; end++)
		{
			Seen w;
			const bool seen = items[end].wall != NULL && SeeWall(*items[end].wall, eyeX, eyeY, w);
			s.wallOf[end] = seen ? (int)s.seen.size() : -1;
			if (seen) s.seen.push_back(w);
		}
		if (!s.seen.empty()) FindCuts(items, i, end, eyeX, eyeY, s);
		size_t cut = 0;
		for (unsigned k = i; k < end; k++)
		{
			const WallOrderItem &it = items[k];
			if (it.overlay) { s.overlays.push_back(k); continue; }
			const Draw d = { (double)it.x - eyeX, (double)it.y - eyeY, it.dist, it.reach, it.ex, it.ey, s.wallOf[k], -1, WallOrderScratch::kListed, k };
			const size_t first = cut;
			while (cut < s.cuts.size() && s.cuts[cut].item == k) cut++;
			if (cut > first && pieces.size() + (cut - first) < pieceLimit) CutDraw(s, d, first, cut, n, pieces);
			else s.draws.push_back(d);
		}
		PackDraws(s, n);
		FindMisplaced(s);
		for (unsigned k = 0; k < s.draws.size(); k++)
			if (s.draws[k].state == WallOrderScratch::kListed) PutOut(s, k, order);
		// [Doruk-Aksoy] A weapon last, over every wall.
		order.insert(order.end(), s.overlays.begin(), s.overlays.end());
	}
}

} }   // namespace zx::hwrender
