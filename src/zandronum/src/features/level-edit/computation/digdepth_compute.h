// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How deep a place is that was dug more than once, by the rule a dig names.

#ifndef ZX_DIGDEPTH_COMPUTE_H
#define ZX_DIGDEPTH_COMPUTE_H

namespace zx { namespace leveledit {

// [Doruk-Aksoy] The digs a pit has had, in map units, kept as sums so any number of them costs the same; `order` counts a level's digs.
struct DigRecord
{
	int count;
	double deepest, shallowest, sum;
	double oldest, newest;
	int oldestOrder, newestOrder;
	double volume;       // [Doruk-Aksoy] the earth taken out over `area`
	double area;
};

DigRecord ComputeDigRecord(double depth, int order, double area);

// [Doruk-Aksoy] Two pits as one, or a pit and the dig that reached it.
DigRecord ComputeJoinedRecord(const DigRecord &a, const DigRecord &b);

// [Doruk-Aksoy] The part of a pit that has this area, as deep as the whole.
DigRecord ComputePartRecord(const DigRecord &r, double area);

// [Doruk-Aksoy] How deep the pit is by a kDigDepths rule, no deeper than `most` unless that is 0.
double ComputeDigDepth(const DigRecord &r, int rule, double most);

}} // namespace zx::leveledit

#endif
