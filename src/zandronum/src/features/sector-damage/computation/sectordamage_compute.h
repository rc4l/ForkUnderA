// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's sector damage model: an amount, a type, an interval and a leak chance, with what each damaging special does in them.

#ifndef ZX_SECTORDAMAGE_COMPUTE_H
#define ZX_SECTORDAMAGE_COMPUTE_H

namespace zx { namespace sectordamage {

// [Doruk-Aksoy] The sector specials that hurt, as p_lnspec.h numbers them (the glue static_asserts each).
enum Special
{
	kStrobeHurt = 68, kHellslime = 69, kNukage = 71, kEnd = 75, kSuperHellslime = 80, kLavaWimpy = 82, kLavaHefty = 83,
	kEastLavaDamage = 84, kSludge = 85, kStrifeStrobeHurt = 104, kStrifeHellslime = 105, kInstantDeath = 115,
	kStrifeSuperHellslime = 116, kHeal = 196,
	kFirstNamed = 65,
	kDamageMask = 0x0300, kSecretMask = 0x0400, kDeathMask = 0x8000, kKillMonstersMask = 0x10000,
};

// [Doruk-Aksoy] A sector special saved before SAVEVER 4561, whose 16 bits held MBF21's death and kill-monsters bits at 0x2000 and 0x4000, in today's numbers.
int ComputeSavedSectorSpecial(int saved);

// [Doruk-Aksoy] The damage types the specials name; the glue maps each to its FName.
enum Type { kTypeNone, kTypeFire, kTypeSlime, kTypeInstantDeath };

// [Doruk-Aksoy] UZDoom's damage flags, and two of ours keeping what a special did before.
enum Flag : unsigned
{
	kEndGodMode = 1u << 0,		// SECF_ENDGODMODE: standing here ends god mode
	kEndLevel = 1u << 1,		// SECF_ENDLEVEL: health 10 or under ends the level (checked every tic, as ours always was)
	kTerrainFx = 1u << 2,		// SECF_DMGTERRAINFX: each hurt splashes the floor's terrain
	kHazard = 1u << 3,			// SECF_HAZARD: Strife's delayed damage, the amount feeding the hazard count
	kExitNormal = 1u << 4,		// SECF_EXIT1: MBF21's death exit
	kExitSecret = 1u << 5,		// SECF_EXIT2: MBF21's secret death exit
	kHealUncapped = 1u << 6,	// ours: Sector_Heal heals to the player's own maximum, where UZDoom stops at 100
	kHurtMonsters = 1u << 7,	// SECMF_HURTMONSTERS: monsters standing here are hurt as players are
	kHarmInAir = 1u << 8,		// SECMF_HARMINAIR: actors in the sector are hurt off the floor too
	kOverridesSpecial = 1u << 9,	// UDMF's damageamount: the sector's own damage replaces its special's, as UZDoom's map loader has it
};

// [Doruk-Aksoy] The flags a map or a script may give a sector's own damage (UDMF's keys).
const unsigned kDamageFlags = kTerrainFx | kHazard | kHurtMonsters | kHarmInAir;

// [Doruk-Aksoy] What a damaging sector does, UZDoom's fields; a negative amount heals.
struct SectorDamage
{
	int amount;
	int interval;
	int leak;	// out of 256, the chance damage leaks through a normal radiation suit
	int type;	// a Type for a special's, unused for a sector's own
	unsigned flags;
};

const int kTelefragDamage = 1000000;	// doomdef.h's TELEFRAG_DAMAGE
const int kDefaultInterval = 32;

// [Doruk-Aksoy] The named special (65 to 255) a sector's special asks for, 0 or a lower number for none: UZDoom's low byte whatever bits sit beside it on a UDMF map, and Zandronum's and Boom's rule on a binary one, where any bit but the secret's makes the special a generalized one.
int ComputeNamedSpecial(int special, bool udmf);

// [Doruk-Aksoy] A special's damage with our numbers, so existing maps play as before; all zero where it does none.
SectorDamage ComputeSpecialDamage(int special, bool udmf);

struct Buckets
{
	int interval;
	int leak;
};

// [Doruk-Aksoy] Sector_SetDamage's old buckets for an amount given no interval: under 20 every 32 tics stopped by a suit, under 50 leaking 5 in 256, else every tic.
Buckets ComputeLegacyBuckets(int amount);

// [Doruk-Aksoy] Whether this tic deals the damage, an interval of 0 or less taken as 32, as UZDoom repairs it.
bool ComputeDamageTic(int time, int interval);

// [Doruk-Aksoy] How a radiation suit guards: none, normal (damage may leak) or UZDoom's Mode Full (none leaks).
enum Protection { kUnprotected, kNormalSuit, kFullSuit };

// [Doruk-Aksoy] Whether a leak roll is drawn: only a normal suit against a chance strictly between 0 and 256, so no special draws one it never drew.
bool ComputeLeakRolls(int protection, int leak);

// [Doruk-Aksoy] Whether the damage gets through: unprotected, or a normal suit leaking (a chance of 256 always does), `roll` the draw where one was made.
bool ComputeDamagePasses(int protection, int leak, int roll);

// [Doruk-Aksoy] How much a sector hurts for the damage tint: lethal damage and death exits as 999, a heal as none.
int ComputeTintDamage(const SectorDamage &damage);

// [Doruk-Aksoy] uzdoom@c48fa818f: whether a TERRAIN flat hurts this tic, every DamageTimeMask+1 tics, a negative mask keeping the old AND so it never divides by 0.
bool ComputeTerrainDamageTic(int time, int damageTimeMask);

// [Doruk-Aksoy] UZDoom's checkForSpecialSector: a player's own body or, with HURTMONSTERS, anything, unless NOSECTORDAMAGE, which FORCESECTORDAMAGE overrules.
bool ComputeSectorDamages(bool noSectorDamage, bool forceSectorDamage, bool isPlayerBody, bool hurtsMonsters);

}} // namespace zx::sectordamage

#endif
