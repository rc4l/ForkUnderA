// [rc4l] MBF21 damage-group predicates (infighting / projectile / splash), extracted pure so they
// are unit-testable off-engine. The engine (p_interaction.cpp / p_map.cpp) reads each actor's group
// field and calls these; no engine headers here so the logic is testable without the game.
// [Doruk-Aksoy] Semantics are UZDoom's: groups stored as written, 0 no group, and the projectile group standing in for the species test.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#ifndef ZX_MBF21_DAMAGE_GROUPS_COMPUTE_H
#define ZX_MBF21_DAMAGE_GROUPS_COMPUTE_H

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] Groups are stored as UZDoom stores them, so DeHackEd or DECORATE group 0 is no group, as it is there.
enum
{
	IG_DEFAULT   = 0,    // no infighting group
	PG_GROUPLESS = -1,   // no projectile immunity at all, even to your own species
	PG_DEFAULT   = 0,    // no projectile group: the species rule
	SG_DEFAULT   = 0,    // no splash group
};

// True when `target` must NOT retaliate against `source`: both share the same, non-default
// infighting group. (P_InfightingImmune.)
bool ComputeInfightingImmune(int targetGroup, int sourceGroup);

// True when `target` is immune to `source`'s projectile damage. (P_ProjectileImmune.)
//   sameSpecies -- [Doruk-Aksoy] the two share a species and the target lacks DOHARMSPECIES, as UZDoom's P_ProjectileImmune reads it.
//   sameActor   -- target IS source (a thing is not made vulnerable to itself by grouplessness).
bool ComputeProjectileImmune(int targetGroup, int sourceGroup, bool sameSpecies, bool sameActor);

// True when `target` is immune to `source`'s splash (radius) damage: both share the same,
// non-default splash group. (P_SplashImmune.)
bool ComputeSplashImmune(int targetGroup, int sourceGroup);

// [Doruk-Aksoy] A group from a save before 4560, which stored DeHackEd's value offset past the sentinels, as stored now.
int ComputeGroupFromOldSave(int stored, bool projectile);

}} // namespace zx::mbf21

#endif // ZX_MBF21_DAMAGE_GROUPS_COMPUTE_H
