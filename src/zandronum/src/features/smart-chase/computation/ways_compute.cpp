// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/ways_compute.h"
#include "features/smart-chase/computation/flood_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

namespace zx { namespace smartchase {

namespace {

// [Doruk-Aksoy] Places on a trail lie this far apart at the least, and further than a run and a jump take a player in a tic none was walked to.
const int64_t kPlaceLeast = 12 * kUnit, kPlaceMost = 96 * kUnit;
const size_t kPlaces = 256;

int64_t Apart(const WayPoint &a, const WayPoint &b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }

} // namespace

int ComputeWayCost(const std::vector<WayPoint> &path, size_t at)
{
	int64_t cost = 0;
	for (size_t k = at + 1; k < path.size(); k++)
	{
		const int64_t dx = std::abs(path[k].x - path[k - 1].x), dy = std::abs(path[k].y - path[k - 1].y);
		cost += std::max(dx, dy) * kStraight + std::min(dx, dy) * (kDiagonal - kStraight);
	}
	return (int)std::max<int64_t>(1, std::min<int64_t>(kMostJump, cost / kCell));
}

int ComputeWayPlace(const std::vector<WayPoint> &path, int64_t x, int64_t y, int64_t z, int64_t reach, int64_t step)
{
	int best = -1;
	int64_t least = reach + 1;
	for (size_t k = 0; k < path.size(); k++)
	{
		const int64_t away = Apart(path[k], WayPoint{ x, y, z });
		if (away >= least || std::abs(path[k].z - z) > step)
			continue;
		least = away;
		best = (int)k;
	}
	return best;
}

int ComputeWayNext(const std::vector<WayPoint> &path, int at, int64_t x, int64_t y, int64_t stride)
{
	const int last = (int)path.size() - 1;
	int next = std::min(at + 1, last);
	while (next < last && Apart(path[(size_t)next], WayPoint{ x, y, 0 }) < stride)
		next++;
	return next;
}

bool ComputeSameEnds(const Grid &grid, int from, int to, int otherFrom, int otherTo)
{
	const int most = 3 * kDiagonal;
	return ComputeStraightCost(grid, from, otherFrom) <= most && ComputeStraightCost(grid, to, otherTo) <= most;
}

void ComputeJumps(const Grid &grid, const Pockets &pockets, const std::vector<Way> &ways, Jumps &out)
{
	out = Jumps();
	if (ways.empty())
		return;
	out.cells.assign((size_t)grid.Cells(), 0);
	out.blocks.assign(pockets.links.size() / 4, 0);
	for (const Way &way : ways)
	{
		out.list.push_back(Jump{ way.to, way.from, ComputeWayCost(way.path, 0) });
		out.cells[(size_t)way.to] = 1;
		out.blocks[(size_t)(ComputePocketNode(grid, pockets, way.to) >> 2)] = 1;
	}
}

bool ComputeWaitsForLanding(Hold &hold, bool taken, int now)
{
	if (!taken)
	{
		hold = Hold{ now, now, 0 };
		return false;
	}
	if (now - hold.last > kHeldGap)
		hold.since = now;
	hold.last = now;
	if (now - hold.since > kMostHeld)
	{
		hold.since = now;
		hold.until = now + kWayRest;
	}
	return now >= hold.until;
}

void ComputeFeeding(const std::vector<std::pair<int32_t, int32_t> > &ways, std::vector<int32_t> &areas)
{
	auto has = [&areas](int32_t area) { return std::find(areas.begin(), areas.end(), area) != areas.end(); };
	for (bool more = true; more;)
	{
		more = false;
		for (const std::pair<int32_t, int32_t> &way : ways)
		{
			if (way.first == 0 || !has(way.second) || has(way.first))
				continue;
			areas.push_back(way.first);
			more = true;
		}
	}
}

std::pair<WayPoint, WayPoint> ComputeLineCrossing(const Wall &line, int64_t x, int64_t y, int64_t z, int64_t before, int64_t behind)
{
	const double dx = (double)line.bx - line.ax, dy = (double)line.by - line.ay, length = std::max(1.0, std::sqrt(dx * dx + dy * dy));
	const double spare = std::min(0.5, before / length);
	const double at = std::max(spare, std::min(1 - spare, ((x - line.ax) * dx + (y - line.ay) * dy) / (length * length)));
	// [Doruk-Aksoy] A line's front is on its right.
	const double mx = line.ax + dx * at, my = line.ay + dy * at, nx = dy / length, ny = -dx / length;
	return { WayPoint{ (int64_t)std::llround(mx + nx * before), (int64_t)std::llround(my + ny * before), z }, WayPoint{ (int64_t)std::llround(mx - nx * behind), (int64_t)std::llround(my - ny * behind), z } };
}

bool Trail::Note(const WayPoint &point)
{
	if (!points.empty() && Apart(points.back(), point) > kPlaceMost)
		Break();
	if (!points.empty() && Apart(points.back(), point) < kPlaceLeast && std::abs(points.back().z - point.z) < kPlaceLeast)
		return false;
	if (points.size() == kPlaces)
	{
		points.erase(points.begin(), points.begin() + kPlaces / 2);
		first += kPlaces / 2;
	}
	points.push_back(point);
	return true;
}

void Trail::Break()
{
	first += (int64_t)points.size();
	points.clear();
	for (Since &last : since)
		last = Since();
}

bool Trail::PathSince(int group, std::vector<WayPoint> &path) const
{
	const int64_t from = since[group].at - first;
	path.clear();
	if (since[group].cell < 0 || from < 0)
		return false;
	path.assign(points.begin() + (size_t)from, points.end());
	return true;
}

bool Trail::Arrive(int group, int cell, bool linked, std::vector<WayPoint> &path)
{
	const Since was = since[group];
	const bool news = was.cell >= 0 && was.cell != cell && (was.off || !linked) && PathSince(group, path);
	since[group].cell = cell;
	since[group].at = first + (int64_t)points.size() - 1;
	since[group].off = false;
	return news;
}

}} // namespace zx::smartchase
