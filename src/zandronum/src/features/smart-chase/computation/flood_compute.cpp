// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/flood_compute.h"

#include <algorithm>
#include <cstdlib>

namespace zx { namespace smartchase {

Onward::Onward()
{
	for (int by = 0; by < 256; by++)
	{
		unsigned on = 0;
		for (int d = 0; d < 8; d++)
			if (by >> d & 1)
				on |= (d & 1) ? 1u << d | 1u << (d - 1) | 1u << ((d + 1) & 7) : 1u << d;
		ways[by] = (uint8_t)on;
		lowest[by] = 0;
		while (by != 0 && !(by >> lowest[by] & 1))
			lowest[by]++;
	}
}

const Onward kOnward;

CellWindow::CellWindow(const Grid &g, const Links &l, int middleCell, int reach) : grid(g), links(l), middle(middleCell), plain(g.waits.empty() && g.twins.empty()), jumps(l.jumps.list.empty() ? nullptr : &l.jumps)
{
	const int i = middle % g.w, j = g.RowOf(middle);
	rect = Rect{ std::max(0, i - reach), std::max(0, j - reach), std::min(g.w - 1, i + reach), std::min(g.h - 1, j + reach) };
	w = rect.i1 - rect.i0 + 1;
	h = rect.j1 - rect.j0 + 1;
	shift = 0;
	while (1 << shift < w)
		shift++;
	first = rect.j0 * g.w + rect.i0;
	for (int d = 0; d < 8; d++)
		ahead[d] = kDirY[d] * (1 << shift) + kDirX[d];
}

int CellWindow::NodeOf(int cell) const
{
	const int i = cell % grid.w, j = grid.RowOf(cell);
	return i < rect.i0 || i > rect.i1 || j < rect.j0 || j > rect.j1 ? -1 : (((j - rect.j0) + grid.LayerOf(cell) * h) << shift) + i - rect.i0;
}

void Distances::Clear(int size)
{
	// [Doruk-Aksoy] Past an eighth of them, wiping all is quicker than one by one.
	if (dist.size() != (size_t)size || count > size / 8)
		dist.assign((size_t)size, kUnreached);
	else
		for (int k = 0; k < count; k++)
			dist[(size_t)reached[(size_t)k].node] = kUnreached;
	count = 0;
	settledTo = 0;
	exhausted = false;
}

void Flood::Start(int size, const std::vector<int> &sources, const std::vector<int> &wanted, unsigned most)
{
	Clear(size);
	std::fill(heads, heads + kBuckets, -1);
	at = 0;
	furthest = most;
	waiting = wantedLeft = settled = 0;
	anyWanted = !wanted.empty();
	if (want.size() != (size_t)size)
		want.assign((size_t)size, 0);
	else
		for (int node : wants)
			want[(size_t)node] = 0;
	wants = wanted;
	for (int node : wanted)
	{
		wantedLeft += want[(size_t)node] ? 0 : 1;
		want[(size_t)node] = 1;
	}
	for (int node : sources)
		if (!ways.empty() && ways.size() == dist.size())
			ways[(size_t)node] = 0xff;
	if (reached.size() < sources.size())
		reached.resize(sources.size());
	for (int node : sources)
	{
		if (dist[(size_t)node] == 0)
			continue;
		dist[(size_t)node] = 0;
		reached[(size_t)count] = Reached{ node, heads[0] };
		heads[0] = count++;
		waiting++;
	}
}

void NodeUse::Reset(int size)
{
	last.assign((size_t)size, -1);
	nodes.clear();
}

void NodeUse::Note(int node, int tic)
{
	if (last[(size_t)node] < 0)
		nodes.push_back(node);
	last[(size_t)node] = tic;
}

void NodeUse::Collect(int tic, int keep, std::vector<int> &out)
{
	size_t kept = 0;
	for (int node : nodes)
	{
		if (tic - last[(size_t)node] > keep)
			last[(size_t)node] = -1;
		else
			nodes[kept++] = node;
	}
	nodes.resize(kept);
	out.insert(out.end(), nodes.begin(), nodes.end());
}

namespace {

bool LeadsCloser(uint16_t here, uint16_t there, int cost, int slack)
{
	return there < here && there + cost <= here + slack;
}

} // namespace

unsigned ComputeNearDirs(const CellWindow &window, const std::vector<uint16_t> &dist, int cell, int slack)
{
	const int node = window.NodeOf(cell);
	if (node < 0 || dist[(size_t)node] == kUnreached)
		return 0;
	unsigned closer = 0;
	const unsigned dirs = window.links.dirs[(size_t)cell];
	for (int d = 0; d < 8; d++)
	{
		if (!(dirs >> d & 1))
			continue;
		const int next = cell + kDirY[d] * window.grid.w + kDirX[d], to = window.NodeOf(next);
		if (to >= 0 && LeadsCloser(dist[(size_t)node], dist[(size_t)to], ((d & 1) ? kDiagonal : kStraight) + window.WaitBetween(cell, next), slack))
			closer |= 1u << d;
	}
	return closer;
}

unsigned ComputeFarDirs(const Grid &grid, const Links &links, const Pockets &pockets, const std::vector<uint16_t> &dist, int cell, int slack)
{
	const PocketGraph graph(grid, pockets);
	const int node = ComputePocketNode(grid, pockets, cell);
	const uint16_t here = dist[(size_t)node];
	if (here == kUnreached)
		return 0;
	const int corner = cell - (cell % grid.w & 1) - (cell / grid.w & 1) * grid.w;
	// [Doruk-Aksoy] Each cell of the pocket: the directions out of it to a closer pocket, and how many steps inside it are left before one.
	unsigned out[4] = { 0, 0, 0, 0 };
	int steps[4] = { 9, 9, 9, 9 };
	auto each = [&](int k, int d, int &to) {
		const int c = corner + (k & 1) + (k >> 1) * grid.w;
		if ((cell % grid.w | 1) >= grid.w && (k & 1))
			return false;
		if ((cell / grid.w | 1) >= grid.Rows() && (k >> 1))
			return false;
		if (pockets.of[(size_t)c] != pockets.of[(size_t)cell] || !(links.dirs[(size_t)c] >> d & 1))
			return false;
		to = c + kDirY[d] * grid.w + kDirX[d];
		return true;
	};
	for (int k = 0; k < 4; k++)
	{
		for (int d = 0; d < 8; d++)
		{
			int to;
			if (!each(k, d, to))
				continue;
			const int next = ComputePocketNode(grid, pockets, to), turn = std::abs(next / 4 - node / 4);
			// [Doruk-Aksoy] Blocks a row apart by exactly the grid's width, or beside each other, are a straight step away.
			const bool straight = turn == 1 || turn == pockets.w;
			if (LeadsCloser(here, dist[(size_t)next], 2 * (straight ? kStraight : kDiagonal) + graph.WaitBetween(node, next), slack))
			{
				out[k] |= 1u << d;
				steps[k] = 0;
			}
		}
	}
	const int own = (cell % grid.w & 1) + (cell / grid.w & 1) * 2;
	if (out[own] != 0)
		return out[own];
	auto inBlock = [&](int k, int d) {
		const int x = (k & 1) + kDirX[d], y = (k >> 1) + kDirY[d];
		return x < 0 || x > 1 || y < 0 || y > 1 ? -1 : y * 2 + x;
	};
	for (int pass = 0; pass < 3; pass++)
	{
		for (int k = 0; k < 4; k++)
		{
			for (int d = 0; d < 8; d++)
			{
				int to;
				const int n = inBlock(k, d);
				if (n >= 0 && each(k, d, to))
					steps[k] = std::min(steps[k], steps[n] + 1);
			}
		}
	}
	unsigned closer = 0;
	for (int d = 0; d < 8; d++)
	{
		int to;
		const int n = inBlock(own, d);
		if (n >= 0 && each(own, d, to) && steps[n] < steps[own])
			closer |= 1u << d;
	}
	return closer;
}

int ComputeStraightCost(const Grid &grid, int from, int to)
{
	const int dx = std::abs(from % grid.w - to % grid.w), dy = std::abs(grid.RowOf(from) - grid.RowOf(to));
	return kStraight * std::max(dx, dy) + (kDiagonal - kStraight) * std::min(dx, dy);
}

int ComputeDirToward(int64_t dx, int64_t dy)
{
	if (dx == 0 && dy == 0)
		return 8;
	const int64_t ax = std::abs(dx), ay = std::abs(dy);
	// [Doruk-Aksoy] Under 22.5 degrees off an axis, whose tangent is 0.41421, it is that axis.
	const int x = ax * 100000 < ay * 41421 ? 0 : (dx > 0 ? 1 : -1);
	const int y = ay * 100000 < ax * 41421 ? 0 : (dy > 0 ? 1 : -1);
	int d = 0;
	while (kDirX[d] != x || kDirY[d] != y)
		d++;
	return d;
}

int ComputeTurnBetween(unsigned dirs, int dir)
{
	int least = 8;
	for (int d = 0; d < 8; d++)
	{
		if (!(dirs >> d & 1))
			continue;
		const int turn = std::abs(d - dir);
		least = std::min(least, std::min(turn, 8 - turn));
	}
	return least;
}

}} // namespace zx::smartchase
