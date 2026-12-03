// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/radiusattack_compute.h"

#include <cmath>

namespace zx { namespace decorateuzdoom {

RadiusRules ComputeRadiusRules(int flags, bool spotNoDamageThrust, bool compatExplode1)
{
	const bool noDamage = (flags & kRadfNoDamage) != 0;
	const bool thrustless = (flags & kRadfThrustless) != 0;
	const bool thrustZ = (flags & kRadfThrustZ) != 0;
	RadiusRules r;
	r.thrustlessDamage = thrustless;
	// [Doruk-Aksoy] As UZDoom's own test reads: NOIMPACTDAMAGE spares the mark only while THRUSTLESS is off.
	r.blastWhenNoDamage = !((flags & kRadfNoImpactDamage) && !thrustless);
	r.thrust = !thrustless && (noDamage || !spotNoDamageThrust);
	r.zKick = (!noDamage || thrustZ) && (!compatExplode1 || thrustZ);
	r.circularDistance = (flags & kRadfCircular) != 0;
	r.circularThrust = (flags & kRadfCircularThrust) != 0;
	return r;
}

bool ComputeRadiusSparesAlly(int flags, bool friendOfSource, bool isSourceOrSpot)
{
	return (flags & kRadfNoAllies) && friendOfSource && !isSourceOrSpot;
}

bool ComputeCircularThrust(double dx, double dy, double dz, double thrust, double out[3])
{
	const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
	if (len == 0)
		return false;
	out[0] = dx / len * thrust;
	out[1] = dy / len * thrust;
	out[2] = dz / len * thrust;
	return true;
}

}} // namespace zx::decorateuzdoom
