// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_WARP_COMPUTE_H
#define ZX_WARP_COMPUTE_H

#include <cstdint>

namespace zx { namespace warp {

// [Doruk-Aksoy] UZDoom's WARPF flags, which compiled ACS and DECORATE hold.
enum Flags
{
	kAbsoluteOffset = 0x1,
	kAbsoluteAngle = 0x2,
	kUseCallerAngle = 0x4,
	kNoCheckPosition = 0x8,
	kInterpolate = 0x10,
	kWarpInterpolation = 0x20,
	kCopyInterpolation = 0x40,
	kStop = 0x80,
	kToFloor = 0x100,
	kTestOnly = 0x200,
	kAbsolutePosition = 0x400,
	kBob = 0x800,
	kMovePtr = 0x1000,
	kUsePtr = 0x2000,
	kCopyVelocity = 0x4000,
	kCopyPitch = 0x8000,
};

// [Doruk-Aksoy] Where a warp puts the caller, in map units: from the reference's position, or absolute; z from the floor when toFloor.
struct WarpPlan
{
	double dx, dy, dz;
	bool absolute;
	bool toFloor;
};

// [Doruk-Aksoy] UZDoom's P_Thing_Warp offsets: a relative offset turned by the angle (its y to the right), the radius offset along the angle and the height offset onto z.
WarpPlan ComputeWarpPlan(double xofs, double yofs, double zofs, double angleRadians, int flags, double refHeight, double refRadius,
	double heightOffset, double radiusOffset);

// [Doruk-Aksoy] The angle the caller ends facing: the given one, plus the caller's or the reference's unless absolute.
uint32_t ComputeWarpAngle(uint32_t given, uint32_t callerAngle, uint32_t referenceAngle, int flags);

// [Doruk-Aksoy] How the caller's last-tic place is set after a warp, as UZDoom: moved with it, copied from the reference's, kept (interpolate), or cleared.
enum Interpolation
{
	kMoveWithWarp,
	kCopyReference,
	kKeepPrevious,
	kClearPrevious,
};
Interpolation ComputeWarpInterpolation(int flags);

// [Doruk-Aksoy] Map units as raw 48.16, rounded to nearest as UZDoom's doubles become fixed point here.
int64_t ComputeWarpRaw(double units);

}} // namespace zx::warp

#endif // ZX_WARP_COMPUTE_H
