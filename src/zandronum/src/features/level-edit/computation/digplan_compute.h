// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a blast that digs into the ground does to the walls there: which lines it cuts, which go, which come and what each has on its sides, worked out whole before any of it is done.

#ifndef ZX_DIGPLAN_COMPUTE_H
#define ZX_DIGPLAN_COMPUTE_H

#include <vector>

#include "features/level-edit/computation/digrough_compute.h"
#include "features/level-edit/computation/leveledit_compute.h"

namespace zx { namespace leveledit {

// [Doruk-Aksoy] How a dig meets what was dug before, DIG_ in ACS: a shape, a depth rule and the rest, which add up.
enum DigFlag
{
	kDigMerge = 0,
	kDigPieces = 1,
	kDigOnlyNew = 2,
	kDigShapes = 3,

	kDigDeepest = 0 << 2,
	kDigShallowest = 1 << 2,
	kDigSum = 2 << 2,
	kDigAverage = 3 << 2,
	kDigVolume = 4 << 2,
	kDigNewest = 5 << 2,
	kDigOldest = 6 << 2,
	kDigDepths = 7 << 2,

	kDigNearest = 1 << 5,
	kDigAlone = 1 << 6,
	kDigCrumble = 1 << 7,
	kDigNoIslands = 1 << 8,
	kDigSameTag = 1 << 9,
	kDigClip = 1 << 10,
	kDigFlags = (1 << 11) - 1,
};
bool ComputeDigFlagsKnown(int flags);

// [Doruk-Aksoy] A polygon's worth of ground blown out, a regular one unless it is rough.
struct Blast
{
	Point centre;
	double radius;
	int corners;
	double angle;
	int tag;
	int flags;
	Roughness rough = Roughness();
	std::vector<int> only = std::vector<int>();   // [Doruk-Aksoy] for a lump, the pits it may dig and nothing else
};

// [Doruk-Aksoy] A line cut at these places, in order from its start; its pieces are numbered along it.
struct DigCut
{
	int line;
	std::vector<Point> at;
};

// [Doruk-Aksoy] What a piece of a line there already has on its sides after, or that it goes since one pit is on both; a sector's index, -1 for none, or a new region.
struct DigPiece
{
	int line, piece;
	int front, back;
	bool gone;
};

// [Doruk-Aksoy] A wall the blast makes, what it dug on its left, so on its back.
struct DigWall
{
	Point a, b;
	int front, back;
};

// [Doruk-Aksoy] A pit as it is after: `sector` the one it was, or -1 for a new one that starts as `like`; `joined` the pits that are in it now, and whether the blast is.
struct DigRegion
{
	int label;
	int sector, like;
	std::vector<int> joined;
	bool blast;
	double area;
};

struct DigPlan
{
	int middle = -1;                 // [Doruk-Aksoy] the region under the blast's middle, -1 when it couldn't dig there
	int ground = -1;
	std::vector<DigCut> cuts;
	std::vector<DigPiece> pieces;    // [Doruk-Aksoy] only those whose sides change
	std::vector<DigWall> walls;
	std::vector<DigRegion> regions;
	std::vector<int> gone;           // [Doruk-Aksoy] pits with nothing left of them
	Point centre = { 0, 0 };
	double blown = 0;                // [Doruk-Aksoy] the blast's whole area
};

// [Doruk-Aksoy] The label of a plan's i-th new region.
inline int NewRegion(int i) { return -2 - i; }

// [Doruk-Aksoy] Closed loops of directed edges, each by its edges in order; at a point several pass, each takes its sharpest left, and one that never closes is left out.
std::vector<std::vector<int>> ComputeLoops(const std::vector<Segment> &edges);

DigPlan ComputeDigPlan(const MapModel &model, const Blast &blast);

}} // namespace zx::leveledit

#endif
