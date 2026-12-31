// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Straight walks at any angle over the maps' cells, for a walker that is not held to the eight directions.
#ifndef ZX_SMARTCHASE_SIGHTLINES_COMPUTE_H
#define ZX_SMARTCHASE_SIGHTLINES_COMPUTE_H

#include "features/smart-chase/computation/walklinks_compute.h"

#include <cstdint>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] Whether the straight line between two points, in sixteenths, only crosses whole edges between linked cells of a layer, at most this many.
bool ComputeLineOpen(const Grid &grid, const Links &links, int layer, int64_t x0, int64_t y0, int64_t x1, int64_t y1, int most);
// [Doruk-Aksoy] The middle of a cell in sixteenths.
void ComputeCellMiddle(const Grid &grid, int cell, int64_t &x, int64_t &y);

// [Doruk-Aksoy] Which of these ways to go on by, at least one of them open: as it went last (8 for no matter), else the one nearest to that.
int ComputeWayOn(unsigned ways, int last);

// [Doruk-Aksoy] Goes down a mapped way from a cell, first the way nearest to last (8 for any), dirs giving the directions that lead closer from each, and finds the farthest cell middle the straight line from (x, y) reaches; how much of the way that is by the maps' costs, 0 when not even the first is reached.
template <class D> int ComputeFarthest(const Grid &grid, const Links &links, int cell, int64_t x, int64_t y, int most, int last, D dirs, int64_t &outx, int64_t &outy)
{
	int found = 0, gone = 0;
	for (int k = 0; k < most; k++)
	{
		const unsigned ways = dirs(cell);
		if (ways == 0)
			break;
		last = ComputeWayOn(ways, last);
		cell += kDirY[last] * grid.w + kDirX[last];
		gone += (last & 1) ? 7 : 5;
		int64_t mx, my;
		ComputeCellMiddle(grid, cell, mx, my);
		if (!ComputeLineOpen(grid, links, grid.LayerOf(cell), x, y, mx, my, 2 * most))
			break;
		found = gone;
		outx = mx;
		outy = my;
	}
	return found;
}

// [Doruk-Aksoy] The same by each way that leads on from the cell, and the point of the one it gets farthest by, as one of several ways of the same length may run into a wall short of a corner and another go straight to it.
template <class D> int ComputeFarthestOfAll(const Grid &grid, const Links &links, int cell, int64_t x, int64_t y, int most, int last, D dirs, int64_t &outx, int64_t &outy)
{
	int best = ComputeFarthest(grid, links, cell, x, y, most, last, dirs, outx, outy);
	for (int way = 0; way < 8; way++)
	{
		int64_t mx, my;
		if (!(dirs(cell) >> way & 1))
			continue;
		const int gone = ComputeFarthest(grid, links, cell, x, y, most, way, dirs, mx, my);
		if (gone <= best)
			continue;
		best = gone;
		outx = mx;
		outy = my;
	}
	return best;
}

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_SIGHTLINES_COMPUTE_H
