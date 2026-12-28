// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a line portal moves what is seen or carried through it, as UZDoom's playsim/portal.cpp SetPortalRotation and P_TranslatePortalXY, Angle and Z do.

#ifndef ZX_PORTALEYE_COMPUTE_H
#define ZX_PORTALEYE_COMPUTE_H

#include <cstdint>

namespace zx { namespace portaltable {

// [Doruk-Aksoy] A line's two ends in map units.
struct PortalLineEnds
{
	double x1, y1, x2, y2;
};

// [Doruk-Aksoy] A position and facing as a line portal carries it: map units and a BAM yaw.
struct PortalPose
{
	double x, y, z;
	uint32_t angle;
};

// [Doruk-Aksoy] One line portal's move: a turn about the origin line's first vertex, onto the destination line's second vertex, and a rise.
struct PortalMove
{
	double fromX, fromY;
	double toX, toY;
	double cosRot, sinRot;
	uint32_t angleDiff;
	double dz;
};

// [Doruk-Aksoy] A portal's move from its two lines, turned by the destination's direction less the origin's and a half turn (none when linked), exact for parallel and square lines; dz from ComputePortalZShift.
PortalMove ComputePortalMove(const PortalLineEnds &origin, const PortalLineEnds &destination, bool linked, double dz);

// [Doruk-Aksoy] The rise a portal gives by its PortalAlign, as P_TranslatePortalZ: the destination's floor (or ceiling) at its second vertex less the origin's at its first, else none.
double ComputePortalZShift(int align, double originFloor, double originCeiling, double destinationFloor, double destinationCeiling);

// [Doruk-Aksoy] An eye (or any point and facing) moved through a portal, as UZDoom's HWLineToLinePortal::Setup moves the view.
PortalPose ComputePortalEye(const PortalMove &move, const PortalPose &eye);

// [Doruk-Aksoy] Whether a point stands strictly in front of a line (side 0), the side a line portal is seen from.
bool ComputeInFrontOfLine(const PortalLineEnds &line, double x, double y);

// [Doruk-Aksoy] Whether a line can't be seen through a portal from the far eye (viewX, viewY), as P_ClipLineToPortal: on the destination line or behind it, an end on it siding with the other end, and one crossing it hidden when the destination lies across it from the eye.
bool ComputePortalHidesLine(const PortalLineEnds &line, const PortalLineEnds &destination, double viewX, double viewY);

// [Doruk-Aksoy] Whether a line portal shows its far side: a destination and the visible flag, as UZDoom's isVisualPortal.
bool ComputeLinePortalShows(int flags, bool hasDestination);

} }

#endif
