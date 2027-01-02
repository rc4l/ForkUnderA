// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portalshot_compute.h"

#include <algorithm>

namespace zx { namespace portaltable {

bool ComputeShotOpensPortal(int64_t z, int64_t floor, int64_t ceiling, bool hasBack, int64_t backFloor, int64_t backCeiling)
{
	return z > floor && z < ceiling && (!hasBack || (z >= backFloor && z <= backCeiling));
}

bool ComputeTracePastPlane(bool down, int64_t z, int64_t planeZ, int64_t lastPlaneZ)
{
	return down ? z < planeZ && planeZ < lastPlaneZ : z > planeZ && planeZ > lastPlaneZ;
}

// [Doruk-Aksoy] Positive to the left of the way from (x1, y1) to (x2, y2), which is behind a line, as P_PointOnLineSide's side 1.
static double SideOf(double x1, double y1, double x2, double y2, double x, double y)
{
	return (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1);
}

double ComputeOffsetEnters(const PortalLineEnds &line, double fromX, double fromY, double toX, double toY)
{
	const double from = SideOf(line.x1, line.y1, line.x2, line.y2, fromX, fromY);
	const double to = SideOf(line.x1, line.y1, line.x2, line.y2, toX, toY);
	if (from > 0 || to <= 0) return -1;
	const double first = SideOf(fromX, fromY, toX, toY, line.x1, line.y1);
	const double second = SideOf(fromX, fromY, toX, toY, line.x2, line.y2);
	if ((first > 0) == (second > 0)) return -1;
	return from / (from - to);
}

bool ComputeRailAdvance(const std::vector<double> &lengths, double step, RailAlong &at)
{
	const size_t before = at.stretch;
	at.left -= step;
	while (at.left <= 0 && at.stretch + 1 < lengths.size()) at.left += lengths[++at.stretch];
	return at.stretch != before;
}

PortalVec ComputeRailNearest(double startX, double startY, double dirX, double dirY, double lengthSquared, double x, double y)
{
	const double r = std::min(1.0, std::max(0.0, ((x - startX) * dirX + (y - startY) * dirY) / lengthSquared));
	const PortalVec v = { startX + r * dirX, startY + r * dirY };
	return v;
}

} }
