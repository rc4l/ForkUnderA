// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/byways_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

namespace zx { namespace smartchase {

std::vector<Stop> ComputeByways(const Grid &grid, const Links &links, int cell, const std::vector<int> &ahead, int off, int behind, int mostCost, size_t mostStops, const std::function<int(int)> &rest, int mostTotal)
{
	const int layer = grid.LayerOf(cell), reach = mostCost / kStraight + 1, side = 2 * reach + 1, w = grid.w;
	const int cx = cell % w, cy = grid.RowOf(cell);
	// [Doruk-Aksoy] A window round the start: the least cost each cell was found for, 0 for the shut ones.
	std::vector<uint16_t> found((size_t)side * side, kUnreached);
	const auto placeOf = [&](int x, int y) { return (size_t)(y - cy + reach) * side + (x - cx + reach); };
	for (size_t k = (size_t)off + 1; k + (size_t)off + 1 < ahead.size(); k++)
	{
		const int x = ahead[k] % w, y = grid.RowOf(ahead[k]);
		for (int j = std::max(y - off, cy - reach); j <= std::min(y + off, cy + reach); j++)
			for (int i = std::max(x - off, cx - reach); i <= std::min(x + off, cx + reach); i++)
				if (std::max(std::abs(i - cx), std::abs(j - cy)) > off)
					found[placeOf(i, j)] = 0;
	}
	struct Next
	{
		int cost, cell, from;
		bool operator>(const Next &other) const { return cost != other.cost ? cost > other.cost : cell > other.cell; }
	};
	std::priority_queue<Next, std::vector<Next>, std::greater<Next>> open;
	std::vector<Stop> stops;
	found[placeOf(cx, cy)] = 1;
	open.push(Next{ 0, cell, 0 });
	while (!open.empty() && stops.size() < mostStops)
	{
		const Next next = open.top();
		open.pop();
		const int x = next.cell % w, y = grid.RowOf(next.cell), at = (int)stops.size();
		// [Doruk-Aksoy] Found again for less since; costs are kept one up, so 0 stays free for the shut cells.
		if (found[placeOf(x, y)] != next.cost + 1)
			continue;
		found[placeOf(x, y)] = 0;
		stops.push_back(Stop{ next.cell, next.from, next.cost });
		for (int d = 0; d < 8; d++)
		{
			if (!(links.dirs[(size_t)next.cell] >> d & 1) || (at == 0 && behind < 8 && std::abs((d - behind + 12) % 8 - 4) <= 1))
				continue;
			const int cost = next.cost + ((d & 1) ? kDiagonal : kStraight), to = next.cell + kDirY[d] * w + kDirX[d];
			if (cost > mostCost || grid.LayerOf(to) != layer || cost + 1 >= found[placeOf(x + kDirX[d], y + kDirY[d])] || (rest && cost + rest(to) > mostTotal))
				continue;
			found[placeOf(x + kDirX[d], y + kDirY[d])] = (uint16_t)(cost + 1);
			open.push(Next{ cost, to, at });
		}
	}
	return stops;
}

std::vector<int> ComputePath(const std::vector<Stop> &stops, int stop)
{
	std::vector<int> path;
	for (; stop > 0; stop = stops[(size_t)stop].from)
		path.push_back(stops[(size_t)stop].cell);
	path.push_back(stops[0].cell);
	std::reverse(path.begin(), path.end());
	return path;
}

int ComputePathAt(const std::vector<int> &path, int at, int cell, int most)
{
	const auto from = path.begin() + at, to = path.begin() + std::min(at + most, (int)path.size());
	const auto found = std::find(from, to, cell);
	return found == to ? -1 : (int)(found - path.begin());
}

int ComputePathReach(const Grid &grid, const Links &links, const std::vector<int> &path, int at, int64_t x, int64_t y, int most)
{
	for (int k = std::min(at + most, (int)path.size()) - 1; k >= at; k--)
	{
		int64_t mx, my;
		ComputeCellMiddle(grid, path[(size_t)k], mx, my);
		if (ComputeLineOpen(grid, links, grid.LayerOf(path[(size_t)k]), x, y, mx, my, 2 * most))
			return k;
	}
	return -1;
}

}} // namespace zx::smartchase
