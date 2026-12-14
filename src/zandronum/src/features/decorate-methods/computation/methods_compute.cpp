// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methods_compute.h"

#include <cmath>

namespace zx { namespace decoratemethods {

namespace {

const double kPi = 3.14159265358979323846;
const double kEqualEpsilon = 1. / 65536;	// [Doruk-Aksoy] uzdoom's EQUAL_EPSILON.

} // namespace

bool ComputeInFov(double angleTo, double yaw, double fov)
{
	if (fov <= 0)
		return true;
	double diff = std::fmod(angleTo - yaw, 360.);
	if (diff > 180)
		diff -= 360;
	else if (diff < -180)
		diff += 360;
	return std::fabs(diff) <= fov;
}

bool ComputeRoughFrontKeeps(double dx, double dy, double yaw)
{
	const double rad = yaw * (kPi / 180);
	const double lineDx = -std::sin(rad), lineDy = -std::cos(rad);
	return dy * lineDx - dx * lineDy <= kEqualEpsilon;
}

}} // namespace zx::decoratemethods
