// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/codeptr_compute.h"

#include <cmath>

namespace zx { namespace mbf21 {

Vel3 ComputeMbf21PitchedVelocity(double speed, double velx, double vely, double velz, double angleRad, double pitchDeg)
{
	const double kPi = 3.14159265358979323846;
	// [Doruk-Aksoy] Doom's pitch points down, so the missile's own is the negated climb angle.
	const double pitch = -std::atan2(velz, std::sqrt(velx * velx + vely * vely)) + pitchDeg * kPi / 180.0;
	const double across = speed * std::cos(pitch);
	return { across * std::cos(angleRad), across * std::sin(angleRad), -speed * std::sin(pitch) };
}

double ComputeDistance2D(double dx, double dy)
{
	return std::sqrt(dx * dx + dy * dy);
}

}} // namespace zx::mbf21
