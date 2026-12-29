// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The translucent pass ordered by which side of each translucent wall a draw stands on, as HWDrawList::SortWallIntoWall and SortSpriteIntoWall do, since a wall's centre says nothing of what is behind its ends.

#ifndef ZX_WALLORDER_COMPUTE_H
#define ZX_WALLORDER_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] How near a wall's line, in map units, counts as on it.
constexpr double kWallOnLine = 0.05;

// [Doruk-Aksoy] An upright flat piece as the map sees it, a line from one end to the other; upright is false for anything else.
struct WallLine
{
	float x1 = 0.f, y1 = 0.f, x2 = 0.f, y2 = 0.f;
	bool  upright = false;
};

// [Doruk-Aksoy] How far (x, y) lies from the wall's line, positive on one side and negative on the other.
double ComputeWallSide(const WallLine &w, double x, double y);

// [Doruk-Aksoy] The line n vertices stand on, for vertices whose x and z are the map's x and y; not upright when they do not share one.
template <typename V>
WallLine ComputeWallLine(const V *v, unsigned n)
{
	WallLine w;
	if (n < 3) return w;
	// [Doruk-Aksoy] The two ends: the vertex farthest from the first, then the one farthest from that.
	auto farthest = [&](unsigned from) {
		unsigned best = from;
		double bestSq = 0.0;
		for (unsigned i = 0; i < n; i++)
		{
			const double dx = (double)v[i].x - v[from].x, dy = (double)v[i].z - v[from].z, sq = dx * dx + dy * dy;
			if (sq > bestSq) { bestSq = sq; best = i; }
		}
		return best;
	};
	const unsigned a = farthest(0), b = farthest(a);
	if (a == b) return w;
	w.x1 = v[a].x; w.y1 = v[a].z; w.x2 = v[b].x; w.y2 = v[b].z;
	w.upright = true;
	for (unsigned i = 0; i < n && w.upright; i++)
	{
		const double off = ComputeWallSide(w, v[i].x, v[i].z);
		w.upright = off <= kWallOnLine && off >= -kWallOnLine;
	}
	return w;
}

// [Doruk-Aksoy] One draw of the pass, already back to front by distance: its centre, its line when it is a translucent wall of the level, whether it is drawn over the whole view (a weapon), the run it stays inside (its layer among the translucent planes), its squared distance from the eye, height included, and how far it reaches from its centre across the map.
// [Doruk-Aksoy] ex and ey are half the way from an upright sprite's left end to its right, its centre midway between them, or 0 for anything that stands on no line.
struct WallOrderItem
{
	float           x, y;
	const WallLine *wall;
	bool            overlay;
	int             run;
	float           dist, reach;
	float           ex, ey;
};

// [Doruk-Aksoy] What of a sprite lies between two places along its line, 0 at its left end and 1 at its right.
struct WallPiece { unsigned item; float from, to; };

// [Doruk-Aksoy] The buffers ComputeWallOrder reuses between frames.
struct WallOrderScratch
{
	enum State { kListed, kWaiting, kOut };
	// [Doruk-Aksoy] A draw from the eye: its wall among seen, or -1, the first of its needs, and what the order calls it.
	struct Draw { double x, y; float dist, reach, ex, ey; int wall, need; State state; unsigned out; };
	// [Doruk-Aksoy] A wall from the eye: its ends, the directions to them, its line's normal and distance, and the distances of its ends and nearest point.
	struct Seen { double x1, y1, x2, y2, ax, ay, bx, by, nx, ny, d, dist1, dist2, nearest; };
	// [Doruk-Aksoy] One later draw that goes before a draw, and the next such.
	struct Need { unsigned draw; int next; };
	// [Doruk-Aksoy] A draw waiting for those before it, how far it has looked for them among the walls and among those behind lists for it, and where its part of behind starts.
	struct Wait { unsigned draw, wall; size_t other, behind; };
	// [Doruk-Aksoy] All of it one run's at a time.
	std::vector<Draw> draws;
	std::vector<Seen> seen;
	std::vector<Need> needs;
	std::vector<Wait> stack;
	// [Doruk-Aksoy] The stretch of a list, farthest first, that the last wall searched, where the next wall's is looked for as it is seldom far off.
	struct Stretch { size_t lo = 0, hi = 0; };
	// [Doruk-Aksoy] Some of a run's draws packed for the searches, a column for each number as four are read at once: how much more and how much less than its place on the map any distance of theirs says, the widest reach, the stretch, and the first listed after the wall searching.
	struct Spots { std::vector<float> x, y, reach, dist; std::vector<unsigned> at; size_t count = 0; double rise = 0.0, dip = 0.0, widest = 0.0; Stretch near; size_t after = 0; };
	// [Doruk-Aksoy] The walls apart as they reach far wider, and the pieces of cut sprites as they stand off the middle their distance is of, either of which would widen every wall's search.
	Spots others, parts, walls;
	// [Doruk-Aksoy] How many of each are listed ahead of a draw.
	struct Ahead { unsigned others, parts, walls; };
	std::vector<Ahead> ahead;
	// [Doruk-Aksoy] For each wall itself while it is listed, else one nearer the next that is (NextListed).
	std::vector<unsigned> nextWall;
	std::vector<unsigned> covered, behind, overlays;
	// [Doruk-Aksoy] One run's sprites that stand on a line, a column for each number as the search for those a wall crosses reads four at once: the line's middle from the eye, half its length, the distance and the item.
	struct Lined { std::vector<float> x, y, ex, ey, dist; std::vector<unsigned> item; Stretch near; } lined;
	// [Doruk-Aksoy] The wall among seen each item is, or -1, and the places walls cross the sprites.
	struct Cut { unsigned item; float at; };
	std::vector<int> wallOf;
	std::vector<Cut> cuts;
};

// [Doruk-Aksoy] Puts order, indices into items already sorted back to front, into wall order: within each run what a wall covers and is beyond it comes before it, and what covers a wall from the eye's side after it.
// [Doruk-Aksoy] A draw moves only when distance has it on the wrong side of such a wall, taking along what must stay before it, since distance has most right and every draw moved is one less that joins its neighbour's batch.
// [Doruk-Aksoy] Two walls go by the line that leaves the other whole, and ones crossing like an X by a centre, where UZDoom would split one; draws that must each go before the next in a ring keep the order distance gave the last pair.
// [Doruk-Aksoy] A sprite standing across a wall is cut where the wall meets it, as SortSpriteIntoWall does, each piece then on one side: an order entry of items.size() + p is pieces[p], and once pieceLimit would be passed a sprite goes whole, by its centre.
void ComputeWallOrder(const std::vector<WallOrderItem> &items, float eyeX, float eyeY, size_t pieceLimit, std::vector<unsigned> &order, std::vector<WallPiece> &pieces, WallOrderScratch &scratch);

} }   // namespace zx::hwrender

#endif
