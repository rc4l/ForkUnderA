// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "trail_compute.h"
#include <cmath>

namespace zx { namespace netsnapshot {

bool ComputeTrailLeftToClients(bool gateOn, bool inEffect, bool projectileHasNetID)
{
	return gateOn && inEffect && projectileHasNetID;
}

double ComputeTrailStep(double velX, double velY, double speed)
{
	const double along = std::sqrt((velX * velX) + (velY * velY));
	return ((along > 0.0) ? along : std::fabs(speed)) / 8.0;
}

SnapTrailPoints ComputeTrailPoints(bool flying, double length, double step, double carry,
	int elapsedTics)
{
	SnapTrailPoints out = { 0, 0.0, 0.0 };
	if (!flying || !(step > 0.0))
		return out;
	// [Kaori-Chani] A carry out of range, as from a step that changed, starts the spacing over.
	if (!(carry >= 0.0) || (carry >= step))
		carry = 0.0;
	if (!(length > 0.0))
	{
		out.carry = carry;
		return out;
	}
	const int tics = (elapsedTics < 1) ? 1 : (elapsedTics > 8) ? 8 : elapsedTics;
	if (length > step * 8.0 * (double)(tics + 1))
		return out;
	const double first = step - carry;
	if (first > length)
	{
		out.carry = carry + length;
		return out;
	}
	// [Kaori-Chani] The tolerance keeps a spawn that lands on the advance's end from rounding away.
	out.count = (unsigned int)std::floor(((length - first) / step) + 1e-9) + 1;
	out.first = first;
	out.carry = length - (first + (step * (double)(out.count - 1)));
	if (out.carry < 0.0)
		out.carry = 0.0;
	return out;
}

}} // namespace zx::netsnapshot
