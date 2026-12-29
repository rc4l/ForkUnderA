// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/digdepth_compute.h"
#include "features/level-edit/computation/digplan_compute.h"

#include <algorithm>

namespace zx { namespace leveledit {

DigRecord ComputeDigRecord(double depth, int order, double area)
{
	return DigRecord{ 1, depth, depth, depth, depth, depth, order, order, depth * area, area };
}

DigRecord ComputeJoinedRecord(const DigRecord &a, const DigRecord &b)
{
	DigRecord r = a;
	r.count += b.count;
	r.deepest = std::max(a.deepest, b.deepest);
	r.shallowest = std::min(a.shallowest, b.shallowest);
	r.sum += b.sum;
	if (b.oldestOrder < a.oldestOrder)
	{
		r.oldest = b.oldest;
		r.oldestOrder = b.oldestOrder;
	}
	if (b.newestOrder > a.newestOrder)
	{
		r.newest = b.newest;
		r.newestOrder = b.newestOrder;
	}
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
	double depth = r.deepest;
	if (rule == kDigShallowest)
		depth = r.shallowest;
	else if (rule == kDigSum)
		depth = r.sum;
	else if (rule == kDigAverage)
		depth = r.sum / r.count;
	else if (rule == kDigVolume)
		depth = r.volume / r.area;
	else if (rule == kDigNewest)
		depth = r.newest;
	else if (rule == kDigOldest)
		depth = r.oldest;
	return most > 0 ? std::min(depth, most) : depth;
}

}} // namespace zx::leveledit
