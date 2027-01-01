// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a shot, a rail's trail and a position beside an actor do at line portals, after UZDoom's FTraceInfo::TraceTraverse, P_DrawRailTrail and GetPortalOffsetPosition.

#ifndef ZX_PORTALSHOT_COMPUTE_H
#define ZX_PORTALSHOT_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

#include "features/portals/computation/portalcross_compute.h"

namespace zx { namespace portaltable {

// [Doruk-Aksoy] Whether a shot at height z goes into a portal line: clear of this side's floor and ceiling, and from floor to ceiling of the sector behind when it has one.
bool ComputeShotOpensPortal(int64_t z, int64_t floor, int64_t ceiling, bool hasBack, int64_t backFloor, int64_t backCeiling);

// [Doruk-Aksoy] Whether a trace at height z is past a linked plane on its way, one further on than the last it went through.
bool ComputeTracePastPlane(bool down, int64_t z, int64_t planeZ, int64_t lastPlaneZ);

// [Doruk-Aksoy] How far along the way from one point to another it goes into a portal line by its front, 0 to 1, or -1 for a way that doesn't.
double ComputeOffsetEnters(const PortalLineEnds &line, double fromX, double fromY, double toX, double toY);

// [Doruk-Aksoy] Where a walk along a rail's stretches stands: the stretch, and how much of it is left.
struct RailAlong
{
	size_t stretch;
	double left;
};

// [Doruk-Aksoy] A step on along the stretches, true if it went on to another; what runs past the last stays on it.
bool ComputeRailAdvance(const std::vector<double> &lengths, double step, RailAlong &at);

// [Doruk-Aksoy] The point of a rail's stretch nearest to a listener, seen from above.
PortalVec ComputeRailNearest(double startX, double startY, double dirX, double dirY, double lengthSquared, double x, double y);

} }

#endif
