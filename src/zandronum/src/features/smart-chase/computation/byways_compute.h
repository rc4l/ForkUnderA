// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Ways a walker could take in place of the shortest one: another that joins it again further on, or a wrong turn.
#ifndef ZX_SMARTCHASE_BYWAYS_COMPUTE_H
#define ZX_SMARTCHASE_BYWAYS_COMPUTE_H

#include "features/smart-chase/computation/flood_compute.h"
#include "features/smart-chase/computation/sightlines_compute.h"
#include "features/smart-chase/computation/walklinks_compute.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace zx { namespace smartchase {

// [Doruk-Aksoy] The cells a mapped way leads over from a cell, which is not among them, dirs as ComputeFarthest takes them.
template <class D> std::vector<int> ComputeAhead(const Grid &grid, int cell, int most, int last, D dirs)
{
	std::vector<int> ahead;
	for (int k = 0; k < most; k++)
	{
		const unsigned ways = dirs(cell);
		if (ways == 0)
			break;
		last = ComputeWayOn(ways, last);
		cell += kDirY[last] * grid.w + kDirX[last];
		ahead.push_back(cell);
	}
	return ahead;
}

// [Doruk-Aksoy] One cell walked to without the shortest way, from which other one, and what the walk to it costs.
struct Stop { int cell, from, cost; };

// [Doruk-Aksoy] Every cell of the layer that can be walked to round the way ahead for at most this cost, nearest first, the start itself the first: off that way by more than so many cells to each side, but as near its start or its end; never setting out within an eighth of a turn of behind, 8 for no such way; with rest, a cell's distance left, only cells that a walk of at most mostTotal in all can lead over.
std::vector<Stop> ComputeByways(const Grid &grid, const Links &links, int cell, const std::vector<int> &ahead, int off, int behind, int mostCost, size_t mostStops, const std::function<int(int)> &rest = nullptr, int mostTotal = 0);
// [Doruk-Aksoy] The cells from the start to a stop, both among them.
std::vector<int> ComputePath(const std::vector<Stop> &stops, int stop);

// [Doruk-Aksoy] The stop from where the target is as near as from the end of the way ahead, by the least total: 0 when none costs at most this much more than the shortest way; dist gives a cell's distance or kUnreached.
template <class D> int ComputeRejoins(const std::vector<Stop> &stops, int here, int goal, int mostMore, D dist)
{
	int best = 0, least = here + mostMore + 1;
	for (size_t k = 1; k < stops.size(); k++)
	{
		const int left = dist(stops[k].cell);
		if (left > goal || stops[k].cost + left >= least)
			continue;
		least = stops[k].cost + left;
		best = (int)k;
	}
	return best;
}

// [Doruk-Aksoy] A stop some way down a wrong turn, picked by the roll: one that costs from least to most to walk to, further from the target than the start by at least half of that and by no more than the walk back takes, or it could not go back that way; 0 for none.
template <class D> int ComputeAstray(const std::vector<Stop> &stops, int here, int least, int most, uint32_t roll, D dist)
{
	std::vector<int> wrong;
	for (size_t k = 1; k < stops.size(); k++)
	{
		const int more = dist(stops[k].cell) - here;
		if (stops[k].cost >= least && stops[k].cost <= most && more >= stops[k].cost / 2 && more <= stops[k].cost + kStraight)
			wrong.push_back((int)k);
	}
	return wrong.empty() ? 0 : wrong[roll % wrong.size()];
}

// [Doruk-Aksoy] A stop from where the target is at most this far but not at once there, picked by the roll; 0 for none.
template <class D> int ComputeRough(const std::vector<Stop> &stops, int reach, uint32_t roll, D dist)
{
	std::vector<int> near;
	for (size_t k = 1; k < stops.size(); k++)
	{
		const int left = dist(stops[k].cell);
		if (left <= reach && left >= reach / 2)
			near.push_back((int)k);
	}
	return near.empty() ? 0 : near[roll % near.size()];
}

// [Doruk-Aksoy] The place of a cell among this many of a path's from at on, or -1.
int ComputePathAt(const std::vector<int> &path, int at, int cell, int most);
// [Doruk-Aksoy] The furthest of this many cells of a path from at on that the straight line from (x, y) reaches, or -1.
int ComputePathReach(const Grid &grid, const Links &links, const std::vector<int> &path, int at, int64_t x, int64_t y, int most);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_BYWAYS_COMPUTE_H
