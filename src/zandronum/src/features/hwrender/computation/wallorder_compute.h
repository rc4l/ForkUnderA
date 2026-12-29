// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The translucent pass ordered by which side of each translucent wall a draw stands on, as HWDrawList::SortWallIntoWall and SortSpriteIntoWall do, since a wall's centre says nothing of what is behind its ends.

#ifndef ZX_WALLORDER_COMPUTE_H
#define ZX_WALLORDER_COMPUTE_H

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

// [Doruk-Aksoy] One draw of the pass, already back to front by distance: its centre, its line when it is a translucent wall of the level, whether it is drawn over the whole view (a weapon), and the run it stays inside (its layer among the translucent planes).
struct WallOrderItem
{
	float           x, y;
	const WallLine *wall;
	bool            overlay;
	int             run;
};

// [Doruk-Aksoy] The buffers ComputeWallOrder reuses between frames.
struct WallOrderScratch
{
	struct Span { unsigned first, count; };
	std::vector<Span> spans;
	std::vector<unsigned> walls, on, close;
};

// [Doruk-Aksoy] Puts order, indices into items already sorted back to front, into wall order: within each run what is beyond a wall from the eye comes before it and what is on the eye's side after it, draws no wall parts keeping their order.
// [Doruk-Aksoy] A wall crossing another's line is not split as UZDoom splits it but goes by its centre, so the line dividing each group is the one that crosses the fewest.
void ComputeWallOrder(const std::vector<WallOrderItem> &items, float eyeX, float eyeY, std::vector<unsigned> &order, WallOrderScratch &scratch);

} }   // namespace zx::hwrender

#endif
