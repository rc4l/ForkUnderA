// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/portals/computation/portaleye_compute.h"
#include "features/portals/computation/portals_compute.h"

#include <cmath>

namespace zx { namespace portaltable {

PortalMove ComputePortalMove(const PortalLineEnds &origin, const PortalLineEnds &destination, bool linked, double dz)
{
	PortalMove m = { origin.x1, origin.y1, destination.x2, destination.y2, 1.0, 0.0, 0u, dz };
	const double sx = origin.x2 - origin.x1, sy = origin.y2 - origin.y1;
	const double dx = destination.x2 - destination.x1, dy = destination.y2 - destination.y1;
	const double lengths = std::sqrt(sx * sx + sy * sy) * std::sqrt(dx * dx + dy * dy);
	if (linked || lengths == 0) return m;
	// [Doruk-Aksoy] A half turn past the angle between them is the negated dot and cross over the lengths, so parallel and square lines turn exactly.
	m.cosRot = -(sx * dx + sy * dy) / lengths;
	m.sinRot = -(sx * dy - sy * dx) / lengths;
	const double turns = std::atan2(m.sinRot, m.cosRot) / (2 * 3.14159265358979323846);
	m.angleDiff = uint32_t(int64_t(std::llround(turns * 4294967296.0)));
	return m;
}

double ComputePortalZShift(int align, double originFloor, double originCeiling, double destinationFloor, double destinationCeiling)
{
	if (align == kPorgFloor) return destinationFloor - originFloor;
	if (align == kPorgCeiling) return destinationCeiling - originCeiling;
	return 0;
}

PortalPose ComputePortalEye(const PortalMove &move, const PortalPose &eye)
{
	const double nx = eye.x - move.fromX, ny = eye.y - move.fromY;
	PortalPose out;
	out.x = nx * move.cosRot - ny * move.sinRot + move.toX;
	out.y = ny * move.cosRot + nx * move.sinRot + move.toY;
	out.z = eye.z + move.dz;
	out.angle = eye.angle + move.angleDiff;
	return out;
}

bool ComputeInFrontOfLine(const PortalLineEnds &line, double x, double y)
{
	return (x - line.x1) * (line.y2 - line.y1) - (y - line.y1) * (line.x2 - line.x1) > 0;
}

bool ComputeLinePortalShows(int flags, bool hasDestination)
{
	return hasDestination && (flags & kPortfVisible) != 0;
}

} }
