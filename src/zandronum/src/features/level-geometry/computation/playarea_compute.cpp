// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-geometry/computation/playarea_compute.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <queue>
#include <utility>
#include <vector>

namespace zx { namespace levelgeometry {

Step ComputeStep(const CrossingFacts &facts)
{
	if (facts.blocks && !facts.canUnblock)
		return Step{ false, 0 };
	if (facts.moves)
		return Step{ true, 0 };
	Step best = { false, 0 };
	for (const Heights &h : facts.at)
	{
		if (std::min(h.fromCeiling, h.toCeiling) - std::max(h.fromFloor, h.toFloor) < kPlayerHeight)
			continue;
		const double climb = std::max(h.toFloor - h.fromFloor, 0.0);
		if (!best.passable || climb < best.climb)
			best = Step{ true, climb };
	}
	return best;
}

std::vector<PlayArea> ComputePlayArea(int sectors, const std::vector<PlayEdge> &edges, const std::vector<int> &starts)
{
	std::vector<PlayArea> areas(sectors, PlayArea{ kPlayNone, 0 });
	std::vector<std::vector<const PlayEdge *>> leaving(sectors);
	for (const PlayEdge &e : edges)
		leaving[e.from].push_back(&e);

	// [Doruk-Aksoy] The lowest climb goes first, so a sector is settled the first time it is taken.
	typedef std::pair<double, int> Entry;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
	for (int s : starts)
		open.push(Entry(0, s));
	while (!open.empty())
	{
		const Entry top = open.top();
		open.pop();
		PlayArea &area = areas[top.second];
		if (area.state == kPlayReached)
			continue;
		area = PlayArea{ kPlayReached, top.first };
		for (const PlayEdge *e : leaving[top.second])
		{
			if (e->step.passable && areas[e->to].state != kPlayReached)
				open.push(Entry(std::max(top.first, e->step.climb), e->to));
		}
	}

	std::vector<int> joined;
	for (int s = 0; s < sectors; s++)
	{
		if (areas[s].state == kPlayReached)
			joined.push_back(s);
	}
	while (!joined.empty())
	{
		const int s = joined.back();
		joined.pop_back();
		for (const PlayEdge *e : leaving[s])
		{
			if (areas[e->to].state != kPlayNone)
				continue;
			areas[e->to].state = kPlayJoined;
			joined.push_back(e->to);
		}
	}
	return areas;
}

bool ComputeInPlay(const PlayArea &area, double climb)
{
	return area.state == kPlayReached && area.climb <= climb;
}

Teleport ComputeTeleport(int special, const int *args)
{
	switch (special)
	{
	case kTeleport:
	case kTeleportNoStop:
		return Teleport{ true, args[0], args[1], 0 };
	case kTeleportNoFog:
		return Teleport{ true, args[0], args[2], 0 };
	case kTeleportLine:
		return Teleport{ true, 0, 0, args[1] };
	default:
		return Teleport{ false, 0, 0, 0 };
	}
}

bool ComputeIsMover(int special)
{
	// [Doruk-Aksoy] The doors, floors, ceilings, lifts, pillars, stairs, crushers and elevators of actionspecials.h, as runs of numbers.
	static const int kMovers[][2] = {
		{ 10, 14 }, { 20, 32 }, { 35, 38 }, { 40, 47 }, { 60, 69 }, { 94, 97 }, { 99, 99 }, { 104, 106 }, { 138, 138 }, { 168, 169 },
		{ 172, 172 }, { 192, 207 }, { 217, 217 }, { 228, 228 }, { 230, 231 }, { 235, 236 }, { 238, 242 }, { 245, 247 }, { 249, 276 },
		{ 279, 280 }, { 284, 284 },
	};
	return std::any_of(std::begin(kMovers), std::end(kMovers), [special](const int (&run)[2]) { return special >= run[0] && special <= run[1]; });
}

bool ComputeMovesBack(int special, int arg0, bool byPlayer)
{
	return byPlayer && arg0 == 0 && ComputeIsMover(special);
}

}} // namespace zx::levelgeometry
