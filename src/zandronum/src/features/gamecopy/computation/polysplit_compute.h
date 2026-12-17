// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a polyobject's segs are sorted along the level's BSP and which subsectors a frame's walk enters a polyobject BSP in, for linking a polyobject where a frame draws it.

#ifndef ZX_POLYSPLIT_COMPUTE_H
#define ZX_POLYSPLIT_COMPUTE_H

#include <vector>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] A seg sorted wholly to a partition's front or back side, or split by it.
enum { kPolySegFront = 0, kPolySegBack = 1, kPolySegSplit = 2 };

// [Doruk-Aksoy] Where linking sorts a polyobject seg against a partition, given which ends lie on it and the sides of its ends and of the polyobject's center.
int ComputePolySegSide(bool v1On, bool v2On, int side1, int side2, int centerSide);

// [Doruk-Aksoy] A subsector a frame built a polyobject BSP of again, and whether any polyobject is in it there.
struct RebuiltSub { int sub; bool holds; };

// [Doruk-Aksoy] The subsectors a frame's walk enters a polyobject BSP in: the tic's, less those rebuilt with none, then those rebuilt that the tic had none in.
std::vector<int> ComputeFrameSubsectors(const std::vector<int> &ticSubs, const std::vector<RebuiltSub> &rebuilt);

}} // namespace zx::gamecopy

#endif // ZX_POLYSPLIT_COMPUTE_H
