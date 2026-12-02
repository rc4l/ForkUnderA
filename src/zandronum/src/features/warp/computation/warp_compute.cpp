// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/warp/computation/warp_compute.h"

#include <cmath>
#include <cstdint>

namespace zx { namespace warp {

WarpPlan ComputeWarpPlan(double xofs, double yofs, double zofs, double angleRadians, int flags, double refHeight, double refRadius,
	double heightOffset, double radiusOffset)
{
	const double rad = radiusOffset * refRadius;
	const double s = std::sin(angleRadians);
	const double c = std::cos(angleRadians);
	WarpPlan plan;
	plan.absolute = (flags & kAbsolutePosition) != 0;
	plan.toFloor = (flags & kToFloor) != 0;
	plan.dz = zofs + refHeight * heightOffset;
	if (!plan.absolute && !(flags & kAbsoluteOffset))
	{
		// [Doruk-Aksoy] In relative mode a positive y is to the right, the inverse of absolute mode.
		const double x = xofs;
		xofs = x * c + yofs * s;
		yofs = x * s - yofs * c;
	}
	plan.dx = xofs + rad * c;
	plan.dy = yofs + rad * s;
	return plan;
}

uint32_t ComputeWarpAngle(uint32_t given, uint32_t callerAngle, uint32_t referenceAngle, int flags)
{
	if (flags & kAbsoluteAngle)
		return given;
	return given + ((flags & kUseCallerAngle) ? callerAngle : referenceAngle);
}

Interpolation ComputeWarpInterpolation(int flags)
{
	if (flags & kWarpInterpolation)
		return kMoveWithWarp;
	if (flags & kCopyInterpolation)
		return kCopyReference;
	return (flags & kInterpolate) ? kKeepPrevious : kClearPrevious;
}

int64_t ComputeWarpRaw(double units)
{
	return std::llround(units * 65536.0);
}

}} // namespace zx::warp
