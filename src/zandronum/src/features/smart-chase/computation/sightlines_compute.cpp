// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/sightlines_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace zx { namespace smartchase {

void ComputeCellMiddle(const Grid &grid, int cell, int64_t &x, int64_t &y)
{
	x = grid.x0 + (int64_t)(cell % grid.w) * kCell + kCell / 2;
	y = grid.y0 + (int64_t)grid.RowOf(cell) * kCell + kCell / 2;
}

int ComputeWayOn(unsigned ways, int last)
{
	int dir = last;
	for (int off = 0; dir == 8 || !(ways >> dir & 1); off++)
		dir = last == 8 ? off & 7 : (last + ((off & 1) ? off / 2 + 1 : 8 - off / 2)) & 7;
	return dir;
}

bool ComputeLineOpen(const Grid &grid, const Links &links, int layer, int64_t x0, int64_t y0, int64_t x1, int64_t y1, int most)
{
	const int from = ComputeCellAt(grid, x0, y0), to = ComputeCellAt(grid, x1, y1);
	if (from < 0 || to < 0)
		return false;
	int i = from % grid.w, j = from / grid.w;
	const int ti = to % grid.w, tj = to / grid.w;
	const int64_t dx = std::abs(x1 - x0), dy = std::abs(y1 - y0);
	const int sx = ti > i ? 1 : -1, sy = tj > j ? 1 : -1;
	// [Doruk-Aksoy] How far the next edge each way is along its own axis.
	int64_t ex = sx > 0 ? (int64_t)(i + 1) * kCell - (x0 - grid.x0) : (x0 - grid.x0) - (int64_t)i * kCell;
	int64_t ey = sy > 0 ? (int64_t)(j + 1) * kCell - (y0 - grid.y0) : (y0 - grid.y0) - (int64_t)j * kCell;
	for (int crossed = 0; i != ti || j != tj; crossed++)
	{
		if (crossed >= most)
			return false;
		// [Doruk-Aksoy] Which edge the line meets first, both at a corner.
		const int64_t first = ex * dy, second = ey * dx;
		const bool alongX = i != ti && (j == tj || first <= second), alongY = j != tj && (i == ti || second <= first);
		const int mx = alongX ? sx : 0, my = alongY ? sy : 0;
		int d = 0;
		while (kDirX[d] != mx || kDirY[d] != my)
			d++;
		const int cell = layer * grid.PerLayer() + j * grid.w + i;
		if (!(links.dirs[(size_t)cell] >> d & 1) || ComputeEdgeOf(grid, links, cell, d) != kEdgeWhole)
			return false;
		i += mx;
		j += my;
		ex += alongX ? kCell : 0;
		ey += alongY ? kCell : 0;
	}
	return true;
}

}} // namespace zx::smartchase
