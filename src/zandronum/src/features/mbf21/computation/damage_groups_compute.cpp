// [rc4l] Implementation of the MBF21 damage-group predicates. See damage_groups_compute.h.
// The three functions are a 1:1 port of DSDA-Doom's P_InfightingImmune / P_ProjectileImmune /
// P_SplashImmune, kept structurally identical so the reference logic is auditable line-for-line.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "damage_groups_compute.h"

namespace zx { namespace mbf21 {

bool ComputeInfightingImmune(int targetGroup, int sourceGroup)
{
	// not default behaviour, and same group
	return targetGroup != IG_DEFAULT &&
	       targetGroup == sourceGroup;
}

bool ComputeProjectileImmune(int targetGroup, int sourceGroup, bool sameSpecies, bool sameActor)
{
	return
		( // PG_GROUPLESS means no immunity, even to your own species
			targetGroup != PG_GROUPLESS ||
			sameActor
		) &&
		(
			( // target type has default behaviour, and things are the same species
				targetGroup == PG_DEFAULT &&
				sameSpecies
			) ||
			( // target type has special behaviour, and things have the same group
				targetGroup != PG_DEFAULT &&
				targetGroup == sourceGroup
			)
		);
}

bool ComputeSplashImmune(int targetGroup, int sourceGroup)
{
	return targetGroup != SG_DEFAULT &&
	       targetGroup == sourceGroup;
}

int ComputeGroupFromOldSave(int stored, bool projectile)
{
	// [Doruk-Aksoy] Projectile groups were offset past PG_DEFAULT and an unused PG_BARON, the others past their default.
	if (projectile)
		return stored >= 2 ? stored - 2 : (stored < 0 ? PG_GROUPLESS : PG_DEFAULT);
	return stored > 0 ? stored - 1 : 0;
}

}} // namespace zx::mbf21
