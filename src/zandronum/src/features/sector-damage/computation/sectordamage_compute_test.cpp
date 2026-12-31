// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-damage/computation/sectordamage_compute.h"

#include <gtest/gtest.h>

using namespace zx::sectordamage;

namespace {

void ExpectDamageOn(bool udmf, int special, int amount, int interval, int leak, int type, unsigned flags = 0)
{
	const SectorDamage d = ComputeSpecialDamage(special, udmf);
	EXPECT_EQ(amount, d.amount) << special;
	EXPECT_EQ(interval, d.interval) << special;
	EXPECT_EQ(leak, d.leak) << special;
	EXPECT_EQ(type, d.type) << special;
	EXPECT_EQ(flags, d.flags) << special;
}

// [Doruk-Aksoy] What a special does on UDMF maps and binary ones alike.
void ExpectDamage(int special, int amount, int interval, int leak, int type, unsigned flags = 0)
{
	ExpectDamageOn(true, special, amount, interval, leak, type, flags);
	ExpectDamageOn(false, special, amount, interval, leak, type, flags);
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

// [Doruk-Aksoy] Void Jumps: 0x84b, friction's bit over dDamage_End, on every sector of a Hexen-format map, whose level ended on the first tic.
TEST(SectorDamage, ABinaryMapsGeneralizedSpecialNamesNoDamage)
{
	ExpectDamageOn(false, 0x84b, 0, 0, 0, kTypeNone);
	ExpectDamageOn(false, 0x1000 | kSuperHellslime, 0, 0, 0, kTypeNone);
	// [Doruk-Aksoy] Boom's silent bit makes nukage a generalized special too, as Zandronum's xlat kept it.
	ExpectDamageOn(false, 0x2000 | kNukage, 0, 0, 0, kTypeNone);
	ExpectDamageOn(false, 0x300 | kHellslime, 20, 32, 5, kTypeSlime);
	ExpectDamageOn(false, 0x100 | kEnd, 5, 32, 0, kTypeFire);
	ExpectDamageOn(false, kDeathMask | 0x200 | kEnd, 0, 0, 0, kTypeNone, kExitNormal);
	// [Doruk-Aksoy] A binary special from 0x8000 up is read signed.
	ExpectDamageOn(false, int(short(0x8000 | kEnd)), kTelefragDamage - 1, 1, 0, kTypeInstantDeath);
}

TEST(SectorDamage, AUdmfMapsLowByteWinsOverTheBitsBesideIt)
{
	ExpectDamageOn(true, 0x84b, 20, 32, 256, kTypeNone, kEndGodMode | kEndLevel);
}

TEST(SectorDamage, TheNamedSpecialFollowsTheMapsFormat)
{
	EXPECT_EQ(kEnd, ComputeNamedSpecial(kEnd, false));
	EXPECT_EQ(kEnd, ComputeNamedSpecial(kEnd | kSecretMask, false));
	EXPECT_EQ(0, ComputeNamedSpecial(0x84b, false));
	EXPECT_EQ(0, ComputeNamedSpecial(-1, false));
	EXPECT_EQ(kEnd, ComputeNamedSpecial(0x84b, true));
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
	EXPECT_EQ(5, ComputeTintDamage(ComputeSpecialDamage(kNukage, false)));
	EXPECT_EQ(20, ComputeTintDamage(ComputeSpecialDamage(kEnd, false)));
	EXPECT_EQ(2, ComputeTintDamage(ComputeSpecialDamage(kStrifeHellslime, false)));
	EXPECT_EQ(8, ComputeTintDamage(ComputeSpecialDamage(kLavaHefty, false)));
	EXPECT_EQ(999, ComputeTintDamage(ComputeSpecialDamage(kInstantDeath, false)));
	EXPECT_EQ(999, ComputeTintDamage(ComputeSpecialDamage(kDeathMask, false)));
	EXPECT_EQ(999, ComputeTintDamage(ComputeSpecialDamage(kDeathMask | 0x200, false)));
	EXPECT_EQ(0, ComputeTintDamage(ComputeSpecialDamage(kHeal, false)));
	EXPECT_EQ(0, ComputeTintDamage(ComputeSpecialDamage(0, false)));
}

TEST(SectorDamage, WhoASectorDamages)
{
	// [Doruk-Aksoy] A player's own body always, a monster or voodoo doll only where monsters are hurt.
	EXPECT_TRUE(ComputeSectorDamages(false, false, true, false));
	EXPECT_FALSE(ComputeSectorDamages(false, false, false, false));
	EXPECT_TRUE(ComputeSectorDamages(false, false, false, true));
	// [Doruk-Aksoy] NOSECTORDAMAGE spares even a player in a monster-hurting sector.
	EXPECT_FALSE(ComputeSectorDamages(true, false, true, true));
	// [Doruk-Aksoy] FORCESECTORDAMAGE hurts a monster anywhere, and overrules NOSECTORDAMAGE.
	EXPECT_TRUE(ComputeSectorDamages(false, true, false, false));
	EXPECT_TRUE(ComputeSectorDamages(true, true, false, false));
}

TEST(SectorDamage, OldSavesKeepWhatTheirSpecialsDid)
{
	// [Doruk-Aksoy] Before 4561 the death bit was 0x2000 and the kill-monsters bit 0x4000, in a signed short.
	EXPECT_EQ(kDeathMask | 0x0200, ComputeSavedSectorSpecial(0x2000 | 0x0200));
	EXPECT_EQ(kKillMonstersMask | 0x0400 | 9, ComputeSavedSectorSpecial(0x4000 | 0x0400 | 9));
	EXPECT_EQ(0x1fff, ComputeSavedSectorSpecial(0x1fff));
	// [Doruk-Aksoy] 0x8000 meant nothing, and a short's sign bits must not become any flag.
	EXPECT_EQ(0, ComputeSavedSectorSpecial(0x8000));
	EXPECT_EQ(0, ComputeSavedSectorSpecial(int(short(0x8000))));
	EXPECT_EQ(kDeathMask | 5, ComputeSavedSectorSpecial(int(short(0xa005))));
}

TEST(SectorDamage, NamedDamageOnAUdmfMapReadsTheLowByteAsUZDoomDoes)
{
	// [Doruk-Aksoy] Nukage keeps its damage beside Boom's silent bit (0x2000 now that it survives the xlat) or friction.
	ExpectDamageOn(true, kNukage | 0x2000, 5, 32, 0, kTypeSlime);
	ExpectDamageOn(true, kNukage | 0x0800, 5, 32, 0, kTypeSlime);
	// [Doruk-Aksoy] A named damage wins over Boom's damage bits, as UZDoom sets it last.
	ExpectDamageOn(true, kNukage | 0x0300, 5, 32, 0, kTypeSlime);
	// [Doruk-Aksoy] A light special beside Boom's damage bits takes the bits' damage.
	ExpectDamage(kFirstNamed | 0x0300, 20, 32, 5, kTypeSlime);
	ExpectDamage(kFirstNamed, 0, 0, 0, kTypeNone);
}

TEST(SectorDamage, TerrainDamageEveryMaskPlusOneTics)
{
	// [Doruk-Aksoy] A mask of 2^n-1 hurts on the same tics as the old AND did.
	for (int t = 0; t < 64; t++)
		EXPECT_EQ((t & 7) == 0, ComputeTerrainDamageTic(t, 7)) << t;
	// [Doruk-Aksoy] Any other mask counts its tics as UZDoom does, where the AND skipped some.
	EXPECT_TRUE(ComputeTerrainDamageTic(11, 10));
	EXPECT_FALSE(ComputeTerrainDamageTic(10, 10));
	EXPECT_TRUE(ComputeTerrainDamageTic(5, 0));
	// [Doruk-Aksoy] A negative mask keeps the AND, never dividing by 0.
	EXPECT_TRUE(ComputeTerrainDamageTic(0, -1));
	EXPECT_FALSE(ComputeTerrainDamageTic(3, -1));
}
