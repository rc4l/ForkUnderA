// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What keeps the building of a polyobject BSP finite: a cut must leave two walls shorter than the one it cuts, and the tree has a depth it may not pass.

#ifndef ZX_POLYCUT_COMPUTE_H
#define ZX_POLYCUT_COMPUTE_H

#include <cmath>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] The side (0 or 1) a wall from (x1, y1) to (x2, y2) goes to whole, when its cut at frac is within `reach` of an end on both axes and would be merged into it, or -1 to cut it; startSide is ClassifyLine's sign for the start, 1 for side 1.
inline int ComputeUncutSide(double x1, double y1, double x2, double y2, double frac, int startSide, double reach)
{
	const double dx = x2 - x1, dy = y2 - y1;
	// [Doruk-Aksoy] The nearer end is the one given up, so a wall shorter than the reach goes where most of it lies.
	const bool nearStart = frac < 0.5;
	const double left = nearStart ? frac : 1 - frac;
	if (std::fabs(left * dx) >= reach || std::fabs(left * dy) >= reach) return -1;
	return (startSide > 0) != nearStart ? 1 : 0;
}

// [Doruk-Aksoy] True while a set `depth` splits down may be split again: a path needs each of the `planes` walls' lines about once, and the limit leaves room for rounding but not for a worker's stack to run out.
bool ComputeMaySplit(unsigned depth, unsigned planes);

} }

#endif
