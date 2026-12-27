// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/follow_compute.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace zx { namespace smartchase {

bool ComputeFollows(int setting, bool smart, bool notSmart)
{
	return setting == 1 ? smart : setting > 1 && !notSmart;
}

bool ComputeOnLeg(uint8_t route)
{
	return route >= 1 && route <= kLegMost;
}

bool ComputeLegEnds(uint8_t &route)
{
	if (route <= 1)
		return true;
	route--;
	return false;
}

uint8_t ComputeRouteDropped(int replans)
{
	return (uint8_t)(kLegMost + 1 + std::max(1, std::min(replans, 63)));
}

uint8_t ComputeRouteApart(unsigned openings, int player)
{
	return (uint8_t)(kApart + 1 + (openings + 7u * (unsigned)player) % 63);
}

bool ComputeIsApart(uint8_t route)
{
	return route > kApart;
}

bool ComputeRouteStaysDropped(uint8_t &route)
{
	if (route <= kLegMost + 1 || route >= kApart)
		return false;
	route--;
	return true;
}

bool SeenAreas::Enter(int32_t to, int now, int keep)
{
	int place = 0;
	for (int k = 0; k < kSeen; k++)
	{
		if (area[k] == to)
		{
			const bool lately = now >= tic[k] && now - tic[k] <= keep;
			tic[k] = now;
			return !lately;
		}
		if (tic[k] < tic[place])
			place = k;
	}
	area[place] = to;
	tic[place] = now;
	return true;
}

bool ComputeStraightClear(const Grid &grid, const Links &links, int from, int to, int most)
{
	int dx = to % grid.w - from % grid.w, dy = to / grid.w - from / grid.w;
	if (std::max(std::abs(dx), std::abs(dy)) > most)
		return false;
	while (dx != 0 || dy != 0)
	{
		const int sx = (dx > 0) - (dx < 0), sy = (dy > 0) - (dy < 0);
		int d = 0;
		while (kDirX[d] != sx || kDirY[d] != sy)
			d++;
		// [Doruk-Aksoy] A gap that takes lining up is no clear way.
		if (!(links.dirs[(size_t)from] >> d & 1) || ComputeEdgeOf(grid, links, from, d) != kEdgeWhole)
			return false;
		from += sy * grid.w + sx;
		dx -= sx;
		dy -= sy;
	}
	return true;
}

DirOrder ComputeDirOrder(unsigned best, unsigned good, int64_t dx, int64_t dy, int olddir, uint32_t roll)
{
	DirOrder order;
	const unsigned any = best | good;
	const int back = olddir < 8 ? (olddir + 4) & 7 : 8;
	unsigned done = 0;
	auto add = [&](int d, unsigned from) {
		if (d >= 8 || d == back || !(from >> d & 1) || (done >> d & 1))
			return;
		done |= 1u << d;
		order.dirs[order.count++] = (uint8_t)d;
	};
	// [Doruk-Aksoy] P_DoNewChaseDir's picks: slantwise first, then the longer way, now and then the shorter one.
	const int64_t near = 10 << 16;
	const int ew = dx > near ? 0 : dx < -near ? 4 : 8, ns = dy > near ? 2 : dy < -near ? 6 : 8;
	const int slant = ew == 8 || ns == 8 ? 8 : ns == 2 ? (ew == 0 ? 1 : 3) : (ew == 0 ? 7 : 5);
	const bool swapped = (std::abs(dy) > std::abs(dx)) != ((roll >> 8 & 3) == 0);
	// [Doruk-Aksoy] One time in four a slightly longer way will do, which keeps their paths apart.
	const unsigned first = (roll & 3) == 0 ? any : best;
	add(slant, first);
	add(swapped ? ns : ew, first);
	add(swapped ? ew : ns, first);
	const int start = (int)(roll >> 16 & 7);
	for (int k = 0; k < 8; k++)
		add((start + k) & 7, best);
	for (int k = 0; k < 8; k++)
		add((start + k) & 7, any);
	if (back < 8 && (any >> back & 1))
		order.dirs[order.count++] = (uint8_t)back;
	return order;
}

bool ComputeRunsOn(const Grid &grid, const Links &links, int cell, int dir, int64_t x, int64_t y)
{
	if (!(links.dirs[(size_t)cell] >> dir & 1))
		return false;
	if (ComputeEdgeOf(grid, links, cell, dir) == kEdgeWhole)
		return true;
	int64_t ex, ey;
	ComputeExitPoint(grid, links, cell, dir, x, y, ex, ey);
	return std::abs(kDirX[dir] != 0 ? ey - y : ex - x) <= kLinedUp;
}

int ComputeLegCalls(const Grid &grid, int cell, int dir, int run, int64_t x, int64_t y, int64_t step)
{
	if (run <= 0 || step <= 0)
		return 1;
	const int64_t along = (dir & 1) ? std::max<int64_t>(1, step * 181 / 256) : step;
	auto left = [&](int way, int at, int64_t from, int64_t pos) {
		const int64_t start = from + (int64_t)at * kCell;
		return way > 0 ? start + (int64_t)run * kCell - pos : way < 0 ? pos - (start - (int64_t)(run - 1) * kCell) + 1 : 0;
	};
	const int64_t far = std::max(left(kDirX[dir], cell % grid.w, grid.x0, x), left(kDirY[dir], grid.RowOf(cell), grid.y0, y));
	return (int)std::max<int64_t>(1, std::min<int64_t>(kLegMost, (far + along - 1) / along));
}

void ComputeStepToward(int64_t dx, int64_t dy, int64_t most, int64_t &outx, int64_t &outy)
{
	outx = dx;
	outy = dy;
	const double fx = (double)dx, fy = (double)dy;
	const int64_t length = (int64_t)std::sqrt(fx * fx + fy * fy) + 1;
	if (length <= most + 1)
		return;
	outx = dx * most / length;
	outy = dy * most / length;
}

}} // namespace zx::smartchase
