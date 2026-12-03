// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/corpse-slide/computation/corpseslide_compute.h"

#include <cmath>

namespace zx { namespace corpseslide {

bool ComputeTorqueApplies(bool enabled, bool clientMode, bool corpse, bool noGravity, bool atRest, double z, double dropoffz)
{
	return enabled && !clientMode && corpse && !noGravity && atRest && z > dropoffz;
}

double ComputeTorqueLever(double lineX, double lineY, double dx, double dy, double x, double y)
{
	// [Doruk-Aksoy] MBF shifts each fixed-point coordinate down to whole units, which rounds toward negative infinity.
	return std::floor(dx) * (std::floor(y) - std::floor(lineY)) - std::floor(dy) * (std::floor(x) - std::floor(lineX));
}

bool ComputeTorqueFalls(double lever, double frontFloor, double backFloor, double z)
{
	return lever < 0 ? frontFloor < z && backFloor >= z : backFloor < z && frontFloor >= z;
}

Push ComputeTorquePush(double lever, double dx, double dy, int gear)
{
	Push p = { 0, 0, gear };
	const double length = std::sqrt(dx * dx + dy * dy);
	if (length <= 0) return p;
	// [Doruk-Aksoy] MBF's sine of the line's angle off its longer axis divided back out by that axis leaves the lever over the line's length, in fixed-point units.
	const double dist = lever * std::ldexp(1.0, kOverdrive - gear) / length / 65536.0;
	double x = dy * dist, y = dx * dist, square = x * x + y * y;
	while (square > 4 && p.gear < kMaxGear)
	{
		p.gear++;
		x /= 2;
		y /= 2;
		square /= 2;
	}
	p.vx = -x;
	p.vy = y;
	return p;
}

int ComputeTorqueGear(bool wasFalling, bool falling, int gear)
{
	if (!wasFalling && !falling) return 0;
	return gear < kMaxGear ? gear + 1 : gear;
}

}} // namespace zx::corpseslide
