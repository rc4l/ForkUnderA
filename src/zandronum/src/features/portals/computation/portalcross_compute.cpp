// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portalcross_compute.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace zx { namespace portaltable {

int ComputeLinePortalTypeSupported(bool netgame)
{
	return netgame ? kPorttVisual : kPorttInteractive;
}

bool ComputeLinePortalPassable(int flags, bool hasDestination)
{
	return hasDestination && (flags & kPortfPassable) != 0;
}

LinePortalState ComputeLoadedLinePortal(const LinePortalState &saved, int setupType, int setupDefFlags, bool hasDestination)
{
	const LinePortalState s = { setupType, hasDestination ? setupDefFlags | (saved.flags & kPortfPolyobj) : 0, setupDefFlags };
	return s;
}

PortalVec ComputePortalTurned(const PortalMove &move, double x, double y)
{
	const PortalVec v = { x * move.cosRot - y * move.sinRot, y * move.cosRot + x * move.sinRot };
	return v;
}

bool ComputeEntersPortal(int oldSide, int newSide)
{
	return oldSide == 0 && newSide == 1;
}

double ComputeCrossingFraction(const PortalLineEnds &line, double fromX, double fromY, double toX, double toY)
{
	const double lx = line.x2 - line.x1, ly = line.y2 - line.y1;
	const double across = (toX - fromX) * ly - (toY - fromY) * lx;
	if (across == 0) return 0;
	return std::min(1.0, std::max(0.0, ((line.x1 - fromX) * ly - (line.y1 - fromY) * lx) / across));
}

PortalVec ComputeStepOffLine(const PortalLineEnds &line, double length)
{
	const double lx = line.x2 - line.x1, ly = line.y2 - line.y1;
	const double along = std::sqrt(lx * lx + ly * ly);
	const PortalVec v = { along > 0 ? ly / along * length : 0, along > 0 ? -lx / along * length : 0 };
	return v;
}

int64_t ComputeUnitsToRaw(double units)
{
	return std::llround(units * 65536.0);
}

PortalVec ComputeClosestOnLine(const PortalLineEnds &line, double x, double y)
{
	const double lx = line.x2 - line.x1, ly = line.y2 - line.y1;
	const double length2 = lx * lx + ly * ly;
	const double along = length2 == 0 ? 0 : std::min(1.0, std::max(0.0, ((x - line.x1) * lx + (y - line.y1) * ly) / length2));
	const PortalVec v = { line.x1 + along * lx, line.y1 + along * ly };
	return v;
}

} }
