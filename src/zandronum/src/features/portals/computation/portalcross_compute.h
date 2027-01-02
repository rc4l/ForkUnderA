// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What crossing a line portal does, after UZDoom's P_TryMove and FPathTraverse::PortalRelocate, and which portals a game may cross.

#ifndef ZX_PORTALCROSS_COMPUTE_H
#define ZX_PORTALCROSS_COMPUTE_H

#include <cstdint>

#include "features/portals/computation/portaleye_compute.h"
#include "features/portals/computation/portals_compute.h"

namespace zx { namespace portaltable {

struct PortalVec
{
	double x, y;
};

// [Doruk-Aksoy] The strongest line portal type a game plays: a netgame's are only looked through until clients predict a crossing.
int ComputeLinePortalTypeSupported(bool netgame);

// [Doruk-Aksoy] Whether things cross a line portal: a destination and the passable flag, as UZDoom's isLinePortal.
bool ComputeLinePortalPassable(int flags, bool hasDestination);

// [Doruk-Aksoy] A saved line portal's type and flags under the type map setup gave it now, so a save from a build that capped it lower crosses too.
LinePortalState ComputeLoadedLinePortal(const LinePortalState &saved, int setupType, int setupDefFlags, bool hasDestination);

// [Doruk-Aksoy] A direction or velocity turned as its portal turns it, as P_TranslatePortalVXVY.
PortalVec ComputePortalTurned(const PortalMove &move, double x, double y);

// [Doruk-Aksoy] Whether a move from one side of a line to the other goes in at its front, the only way into a line portal.
bool ComputeEntersPortal(int oldSide, int newSide);

// [Doruk-Aksoy] How far along a move the line is met, 0 to 1, and 0 for a move along it.
double ComputeCrossingFraction(const PortalLineEnds &line, double fromX, double fromY, double toX, double toY);

// [Doruk-Aksoy] A step of a length straight off a line's front.
PortalVec ComputeStepOffLine(const PortalLineEnds &line, double length);

// [Doruk-Aksoy] Map units as a 48.16 fixed_t's raw value, rounded, the whole coordinate range kept.
int64_t ComputeUnitsToRaw(double units);

// [Doruk-Aksoy] The point of a line nearest to a point.
PortalVec ComputeClosestOnLine(const PortalLineEnds &line, double x, double y);

} }

#endif
