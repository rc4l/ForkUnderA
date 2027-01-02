// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A walk split by view angle: each slice's clipper is open only over its share of the view, and each subsector is numbered by its place in the order one walk reaches them.

#ifndef ZX_WALKSLICES_COMPUTE_H
#define ZX_WALKSLICES_COMPUTE_H

#include "features/visibility/computation/clipranges_compute.h"
#include "features/visibility/computation/coverage_compute.h"

#include <vector>

namespace zx { namespace visibility {

// [Doruk-Aksoy] How many slices a walk is split into: `asked` (-1 is one a lane), no more than `most`, and one when the view's last walk tried fewer segs than `least`.
int ComputeSliceCount(int asked, int lanes, int most, long long tried, int least);

// [Doruk-Aksoy] A view other than the player's: a camera texture's, a stack's, a skybox's, or a mirror's or line portal's.
enum ViewKind { kViewCamera, kViewStack, kViewSkybox, kViewLine };

// [Doruk-Aksoy] One number for view `id` of `kind` seen `depth` views deep, each its own, by which what its last walk measured is found again.
unsigned long long ComputeViewKey(ViewKind kind, int id, int depth);

// [rc4l] The pseudo-angles that split the view open past the frustum (`halfAngle` either side of `viewAngle`, the whole turn from half a turn up) into `count` slices at `edges`, fractions of that view from 0 to 1: bounds[k] to bounds[k + 1] is slice k, rising and wrapping.
void ComputeWalkSlices(unsigned viewAngle, unsigned halfAngle, int count, const double *edges, unsigned *bounds);

// [rc4l] Slice edges as fractions of the open view, moved halfway from `edges` to where each slice would get an equal share of the `work` the last walk measured in it, and kept `minGap` apart.
void ComputeBalancedSlices(const double *edges, const long long *work, int count, double minGap, double *out);

// [rc4l] Block everything but the open slice from `from` to `to`, as a slice's clipper starts out beside the frustum's own block, for good, so a covered subsector of a stacked view opens it no further.
void ComputeSliceSeed(ClipRanges &clip, unsigned from, unsigned to);

// [rc4l] Each node's subsector count, so a walk can number each subsector by its place in the front-to-back order from any eye: the front child's leaves come first.
void ComputeLeafCounts(const CoverageNode *nodes, int count, std::vector<int> &leaves);

// [rc4l] A box's sides as a node keeps them, raw 16.16.
enum { kBoxTop, kBoxBottom, kBoxLeft, kBoxRight };

// [Doruk-Aksoy] Per node child b (node * 2 + child, `children` of them) a box round every seg under it and the node's own (`given`, raw), in whole units rounded outward, since a node's keeps whole units and a vertex between them can lie outside it.
// [Doruk-Aksoy] A slice that passes such a box over then misses nothing in it, and every slice sees just what one walk does.
// [rc4l] Subsector i of `subs` holds segs subFirst[i] on, subCount[i] of them, each seg's two ends four numbers in `points`; subUp and nodeUp give each subsector's and node's node child, -1 at the root.
void ComputeWalkBoxes(const int *nodeUp, const int *subUp, int subs, const int *subFirst, const int *subCount, const long long *points,
	const long long *given, int children, std::vector<int> &boxes);

}} // namespace zx::visibility

#endif // ZX_WALKSLICES_COMPUTE_H
