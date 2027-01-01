// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/digdepth_compute.h"
#include "features/level-edit/computation/digplan_compute.h"

#include <algorithm>
#include <map>
#include <utility>

namespace zx { namespace leveledit {

DigRecord ComputeDigRecord(double depth, int order, double area)
{
	return DigRecord{ { { order, depth } }, depth * area, area };
}

DigRecord ComputeJoinedRecord(const DigRecord &a, const DigRecord &b)
{
	DigRecord r = a;
	r.depths.insert(b.depths.begin(), b.depths.end());
	r.volume += b.volume;
	r.area += b.area;
	return r;
}

DigRecord ComputePartRecord(const DigRecord &r, double area)
{
	DigRecord part = r;
	part.volume = r.volume * area / r.area;
	part.area = area;
	return part;
}

double ComputeDigDepth(const DigRecord &r, int rule, double most)
{
	double deepest = 0, shallowest = r.depths.begin()->second, sum = 0;
	for (const std::pair<const int, double> &d : r.depths)
	{
		deepest = std::max(deepest, d.second);
		shallowest = std::min(shallowest, d.second);
		sum += d.second;
	}
	double depth = deepest;
	if (rule == kDigShallowest)
		depth = shallowest;
	else if (rule == kDigSum)
		depth = sum;
	else if (rule == kDigAverage)
		depth = sum / r.depths.size();
	else if (rule == kDigVolume)
		depth = r.volume / r.area;
	else if (rule == kDigNewest)
		depth = r.depths.rbegin()->second;
	else if (rule == kDigOldest)
		depth = r.depths.begin()->second;
	return most > 0 ? std::min(depth, most) : depth;
}

}} // namespace zx::leveledit
