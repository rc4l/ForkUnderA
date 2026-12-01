// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-damage/computation/sectordamage_compute.h"

#include <gtest/gtest.h>

using namespace zx::sectordamage;

namespace {

void ExpectDamage(int special, int amount, int interval, int leak, int type, unsigned flags = 0)
{
	const SectorDamage d = ComputeSpecialDamage(special);
	EXPECT_EQ(amount, d.amount) << special;
	EXPECT_EQ(interval, d.interval) << special;
	EXPECT_EQ(leak, d.leak) << special;
	EXPECT_EQ(type, d.type) << special;
	EXPECT_EQ(flags, d.flags) << special;
}

} // namespace

// [Doruk-Aksoy] Golden: what P_PlayerInSpecialSector did for each named special before the model, as amount, interval, leak and type.
TEST(SectorDamage, NamedSpecialsKeepTheirOldDamage)
{
	ExpectDamage(kHeal, -1, 32, 0, kTypeNone, kHealUncapped);
	ExpectDamage(kInstantDeath, 999, 1, 256, kTypeInstantDeath);
	ExpectDamage(kHellslime, 10, 32, 0, kTypeSlime);
	ExpectDamage(kNukage, 5, 32, 0, kTypeSlime);
	ExpectDamage(kStrifeStrobeHurt, 5, 32, 0, kTypeSlime);
	ExpectDamage(kSludge, 4, 32, 0, kTypeSlime);
	ExpectDamage(kSuperHellslime, 20, 32, 5, kTypeSlime);
	ExpectDamage(kStrobeHurt, 20, 32, 5, kTypeSlime);
	ExpectDamage(kStrifeHellslime, 2, 32, 0, kTypeSlime, kHazard);
	ExpectDamage(kStrifeSuperHellslime, 4, 32, 0, kTypeSlime, kHazard);
	ExpectDamage(kEnd, 20, 32, 256, kTypeNone, kEndGodMode | kEndLevel);
	ExpectDamage(kLavaWimpy, 5, 16, 256, kTypeFire, kTerrainFx);
	ExpectDamage(kEastLavaDamage, 5, 16, 256, kTypeFire, kTerrainFx);
	ExpectDamage(kLavaHefty, 8, 16, 256, kTypeFire, kTerrainFx);
	ExpectDamage(65, 0, 0, 0, kTypeNone);
	// [Doruk-Aksoy] The secret bit changes nothing.
	ExpectDamage(kNukage | kSecretMask, 5, 32, 0, kTypeSlime);
}

TEST(SectorDamage, BoomAndMbf21BitsKeepTheirOldDamage)
{
	ExpectDamage(0x000, 0, 0, 0, kTypeNone);
	ExpectDamage(0x100, 5, 32, 0, kTypeFire);
	ExpectDamage(0x200, 10, 32, 0, kTypeSlime);
	ExpectDamage(0x300, 20, 32, 5, kTypeSlime);
	// [Doruk-Aksoy] A light special under 65 with damage bits still hurts by its bits.
	ExpectDamage(0x300 | 1, 20, 32, 5, kTypeSlime);
	ExpectDamage(kDeathMask, kTelefragDamage - 1, 1, 0, kTypeInstantDeath);
	ExpectDamage(kDeathMask | 0x100, kTelefragDamage, 1, 256, kTypeInstantDeath);
	ExpectDamage(kDeathMask | 0x200, 0, 0, 0, kTypeNone, kExitNormal);
	ExpectDamage(kDeathMask | 0x300, 0, 0, 0, kTypeNone, kExitSecret);
}

TEST(SectorDamage, SetDamageWithoutAnIntervalTakesTheOldBuckets)
{
	EXPECT_EQ(32, ComputeLegacyBuckets(19).interval);
	EXPECT_EQ(0, ComputeLegacyBuckets(19).leak);
	EXPECT_EQ(32, ComputeLegacyBuckets(20).interval);
	EXPECT_EQ(5, ComputeLegacyBuckets(49).leak);
	EXPECT_EQ(1, ComputeLegacyBuckets(50).interval);
	EXPECT_EQ(256, ComputeLegacyBuckets(50).leak);
}

TEST(SectorDamage, DamageFallsOnTheIntervalsMultiples)
{
	EXPECT_TRUE(ComputeDamageTic(64, 32));
	EXPECT_FALSE(ComputeDamageTic(65, 32));
	EXPECT_TRUE(ComputeDamageTic(48, 16));
	EXPECT_TRUE(ComputeDamageTic(7, 1));
	// [Doruk-Aksoy] An interval of 0 or less is UZDoom's repaired 32.
	EXPECT_TRUE(ComputeDamageTic(96, 0));
	EXPECT_FALSE(ComputeDamageTic(97, -3));
}

// [Doruk-Aksoy] A roll only for a normal suit against a real chance: the specials that never drew one still don't.
TEST(SectorDamage, OnlyANormalSuitAgainstAPartialLeakRolls)
{
	EXPECT_TRUE(ComputeLeakRolls(kNormalSuit, 5));
	EXPECT_FALSE(ComputeLeakRolls(kNormalSuit, 0));
	EXPECT_FALSE(ComputeLeakRolls(kNormalSuit, 256));
	EXPECT_FALSE(ComputeLeakRolls(kUnprotected, 5));
	EXPECT_FALSE(ComputeLeakRolls(kFullSuit, 5));
}

TEST(SectorDamage, ASuitStopsDamageUnlessItLeaks)
{
	EXPECT_TRUE(ComputeDamagePasses(kUnprotected, 0, 255));
	EXPECT_FALSE(ComputeDamagePasses(kNormalSuit, 0, 0));
	EXPECT_TRUE(ComputeDamagePasses(kNormalSuit, 5, 4));
	EXPECT_FALSE(ComputeDamagePasses(kNormalSuit, 5, 5));
	EXPECT_TRUE(ComputeDamagePasses(kNormalSuit, 256, 255));
	EXPECT_FALSE(ComputeDamagePasses(kFullSuit, 256, 0));
}

// [Doruk-Aksoy] Golden: the damage tint's old table, read from the model.
TEST(SectorDamage, TheTintReadsWhatTheOldTableDid)
{
	EXPECT_EQ(5, ComputeTintDamage(ComputeSpecialDamage(kNukage)));
	EXPECT_EQ(20, ComputeTintDamage(ComputeSpecialDamage(kEnd)));
	EXPECT_EQ(2, ComputeTintDamage(ComputeSpecialDamage(kStrifeHellslime)));
	EXPECT_EQ(8, ComputeTintDamage(ComputeSpecialDamage(kLavaHefty)));
	EXPECT_EQ(999, ComputeTintDamage(ComputeSpecialDamage(kInstantDeath)));
	EXPECT_EQ(999, ComputeTintDamage(ComputeSpecialDamage(kDeathMask)));
	EXPECT_EQ(999, ComputeTintDamage(ComputeSpecialDamage(kDeathMask | 0x200)));
	EXPECT_EQ(0, ComputeTintDamage(ComputeSpecialDamage(kHeal)));
	EXPECT_EQ(0, ComputeTintDamage(ComputeSpecialDamage(0)));
}
