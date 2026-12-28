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

int ComputeNamedSpecial(int special, bool udmf)
{
	special &= ~kSecretMask;
	if (udmf)
		return special & 0xff;
	return special >= 0 && special <= 0xff ? special : 0;
}

SectorDamage ComputeSpecialDamage(int special, bool udmf)
{
	switch (ComputeNamedSpecial(special, udmf))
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
	default:					break;	// [Doruk-Aksoy] no named damage, so the generalized bits decide, none at all for 255 or under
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

int ComputeSavedSectorSpecial(int saved)
{
	// [Doruk-Aksoy] Only the low 13 bits kept their meaning, and 0x8000 meant nothing then, so it must not turn into death now.
	const int bits = saved & 0xffff;
	return (bits & 0x1fff) | ((bits & 0x2000) ? int(kDeathMask) : 0) | ((bits & 0x4000) ? int(kKillMonstersMask) : 0);
}

bool ComputeTerrainDamageTic(int time, int damageTimeMask)
{
	if (damageTimeMask < 0)
		return (time & damageTimeMask) == 0;
	return time % (damageTimeMask + 1) == 0;
}

bool ComputeSectorDamages(bool noSectorDamage, bool forceSectorDamage, bool isPlayerBody, bool hurtsMonsters)
{
	return (!noSectorDamage || forceSectorDamage) && (isPlayerBody || hurtsMonsters || forceSectorDamage);
}

}} // namespace zx::sectordamage
