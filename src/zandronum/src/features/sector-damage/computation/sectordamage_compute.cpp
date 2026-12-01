// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-damage/computation/sectordamage_compute.h"

namespace zx { namespace sectordamage {

namespace {

SectorDamage Make(int amount, int interval, int leak, int type, unsigned flags = 0)
{
	SectorDamage d = { amount, interval, leak, type, flags };
	return d;
}

} // namespace

SectorDamage ComputeSpecialDamage(int special)
{
	special &= ~kSecretMask;
	if (special >= kFirstNamed && special <= 255)
	{
		switch (special)
		{
		case kHeal:					return Make(-1, 32, 0, kTypeNone, kHealUncapped);
		case kInstantDeath:			return Make(999, 1, 256, kTypeInstantDeath);
		case kHellslime:			return Make(10, 32, 0, kTypeSlime);
		case kNukage:
		case kStrifeStrobeHurt:		return Make(5, 32, 0, kTypeSlime);
		case kSludge:				return Make(4, 32, 0, kTypeSlime);
		case kSuperHellslime:
		case kStrobeHurt:			return Make(20, 32, 5, kTypeSlime);
		case kStrifeHellslime:		return Make(2, 32, 0, kTypeSlime, kHazard);
		case kStrifeSuperHellslime:	return Make(4, 32, 0, kTypeSlime, kHazard);
		case kEnd:					return Make(20, 32, 256, kTypeNone, kEndGodMode | kEndLevel);
		case kLavaWimpy:
		case kEastLavaDamage:		return Make(5, 16, 256, kTypeFire, kTerrainFx);
		case kLavaHefty:			return Make(8, 16, 256, kTypeFire, kTerrainFx);
		default:					return Make(0, 0, 0, kTypeNone);
		}
	}
	if (special & kDeathMask)
	{
		// [Doruk-Aksoy] MBF21: every tic, the first stopped by any suit, the second by none, the exits killing everyone first.
		switch (special & kDamageMask)
		{
		case 0x000:	return Make(kTelefragDamage - 1, 1, 0, kTypeInstantDeath);
		case 0x100:	return Make(kTelefragDamage, 1, 256, kTypeInstantDeath);
		case 0x200:	return Make(0, 0, 0, kTypeNone, kExitNormal);
		default:	return Make(0, 0, 0, kTypeNone, kExitSecret);
		}
	}
	switch (special & kDamageMask)
	{
	case 0x100:	return Make(5, 32, 0, kTypeFire);
	case 0x200:	return Make(10, 32, 0, kTypeSlime);
	case 0x300:	return Make(20, 32, 5, kTypeSlime);
	default:	return Make(0, 0, 0, kTypeNone);
	}
}

Buckets ComputeLegacyBuckets(int amount)
{
	Buckets b;
	if (amount < 20)
	{
		b.interval = 32;
		b.leak = 0;
	}
	else if (amount < 50)
	{
		b.interval = 32;
		b.leak = 5;
	}
	else
	{
		b.interval = 1;
		b.leak = 256;
	}
	return b;
}

bool ComputeDamageTic(int time, int interval)
{
	if (interval <= 0)
		interval = kDefaultInterval;
	return time % interval == 0;
}

bool ComputeLeakRolls(int protection, int leak)
{
	return protection == kNormalSuit && leak > 0 && leak < 256;
}

bool ComputeDamagePasses(int protection, int leak, int roll)
{
	if (protection == kUnprotected)
		return true;
	if (protection == kFullSuit)
		return false;
	return leak >= 256 || (leak > 0 && roll < leak);
}

int ComputeTintDamage(const SectorDamage &damage)
{
	if (damage.flags & (kExitNormal | kExitSecret))
		return 999;
	if (damage.amount <= 0)
		return 0;
	return damage.amount >= 999 ? 999 : damage.amount;
}

}} // namespace zx::sectordamage
