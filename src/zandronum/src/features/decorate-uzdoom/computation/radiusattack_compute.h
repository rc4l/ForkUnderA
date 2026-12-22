// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_RADIUSATTACK_COMPUTE_H
#define ZX_RADIUSATTACK_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] P_RadiusAttack's RADF_ flags, as UZDoom's p_local.h numbers them.
enum RadiusFlags
{
	kRadfHurtSource = 1,
	kRadfNoImpactDamage = 2,
	kRadfSourceIsSpot = 4,
	kRadfNoDamage = 8,
	kRadfThrustZ = 16,
	kRadfThrustless = 64,
	kRadfNoAllies = 128,
	kRadfCircular = 256,
	kRadfCircularThrust = 512,
};

// [Doruk-Aksoy] What UZDoom's P_RadiusAttack does to a thing in reach for a set of RADF_ flags.
struct RadiusRules
{
	bool thrustlessDamage;	// the damage carries DMG_THRUSTLESS
	bool blastWhenNoDamage;	// a thrust-only blast marks a monster MF2_BLASTED
	bool thrust;			// the blast pushes at all
	bool zKick;				// a flat push also lifts
	bool circularDistance;	// the falloff reads the straight 3D distance, not the square box
	bool circularThrust;	// the push points from the blast's centre to the thing's
};

RadiusRules ComputeRadiusRules(int flags, bool spotNoDamageThrust, bool compatExplode1);

// [Doruk-Aksoy] Whether RADF_NOALLIES spares a thing: a friend of the source, never the source or the blast itself.
bool ComputeRadiusSparesAlly(int flags, bool friendOfSource, bool isSourceOrSpot);

// [Doruk-Aksoy] RADF_CIRCULARTHRUST's push, thrust along the unit vector of (dx, dy, dz); false for a zero vector, which pushes nothing.
bool ComputeCircularThrust(double dx, double dy, double dz, double thrust, double out[3]);

// [Doruk-Aksoy] The full-damage distance UZDoom's P_RadiusAttack keeps: from 0 to just inside the blast's reach.
double ComputeRadiusFullDistance(double fulldamagedistance, double bombdistance);

// [Doruk-Aksoy] UZDoom's GetOldRadiusDamage before splash and damage factors: falling off from fulldamagedistance to bombdistance, -1 out of reach.
int ComputeOldRadiusDamage(int bombdamage, double dist, double bombdistance, double fulldamagedistance);

}} // namespace zx::decorateuzdoom

#endif // ZX_RADIUSATTACK_COMPUTE_H
