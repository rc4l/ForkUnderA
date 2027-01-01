// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstdint>

#include "features/acs-parity/computation/acsolder_compute.h"

using namespace zx::acsparity;

namespace {

constexpr int32_t kOne = 0x10000;

TEST(AcsOlderCompute, FixedDivDividesInRange)
{
	EXPECT_EQ(kOne / 2, ComputeAcsFixedDiv(kOne, 2 * kOne));
	EXPECT_EQ(-3 * kOne / 2, ComputeAcsFixedDiv(-3 * kOne, 2 * kOne));
	EXPECT_EQ(3 * kOne / 2, ComputeAcsFixedDiv(-3 * kOne, -2 * kOne));
	// [Doruk-Aksoy] The largest dividend that still fits beside a divisor of one.
	EXPECT_EQ(0x7FFF0000, ComputeAcsFixedDiv(0x7FFF0000, kOne));
}

TEST(AcsOlderCompute, FixedDivClampsPastThirtyTwoBits)
{
	// [Doruk-Aksoy] 32767 / 0.5 is 65534, which a 48.16 quotient cut to 32 bits made negative.
	EXPECT_EQ(INT32_MAX, ComputeAcsFixedDiv(0x7FFF0000, kOne / 2));
	EXPECT_EQ(INT32_MIN, ComputeAcsFixedDiv(-0x7FFF0000, kOne / 2));
	EXPECT_EQ(INT32_MIN, ComputeAcsFixedDiv(INT32_MIN, kOne));
}

TEST(AcsOlderCompute, FixedDivByZeroClampsBySign)
{
	EXPECT_EQ(INT32_MAX, ComputeAcsFixedDiv(kOne, 0));
	EXPECT_EQ(INT32_MIN, ComputeAcsFixedDiv(-kOne, 0));
	EXPECT_EQ(INT32_MAX, ComputeAcsFixedDiv(0, 0));
}

TEST(AcsOlderCompute, SinAndCosAtTheQuarters)
{
	EXPECT_EQ(0, ComputeAcsSin(0));
	EXPECT_EQ(kOne, ComputeAcsSin(16384));
	EXPECT_EQ(0, ComputeAcsSin(32768));
	EXPECT_EQ(-kOne, ComputeAcsSin(49152));
	EXPECT_EQ(kOne, ComputeAcsCos(0));
	EXPECT_EQ(0, ComputeAcsCos(16384));
	EXPECT_EQ(-kOne, ComputeAcsCos(32768));
	EXPECT_EQ(kOne, ComputeAcsCos(65536));
}

TEST(AcsOlderCompute, SinAndCosAreExactBetweenTableSteps)
{
	// [Doruk-Aksoy] sin(2pi/65536) is 6.28 / 65536; the 8192-entry table answered 25 here.
	EXPECT_EQ(6, ComputeAcsSin(1));
	EXPECT_EQ(-6, ComputeAcsSin(-1));
	EXPECT_EQ(46341, ComputeAcsSin(8192));
	EXPECT_EQ(46341, ComputeAcsCos(8192));
	EXPECT_EQ(kOne, ComputeAcsCos(1));
}

TEST(AcsOlderCompute, VectorAngleQuadrants)
{
	EXPECT_EQ(0, ComputeAcsVectorAngle(kOne, 0));
	EXPECT_EQ(8192, ComputeAcsVectorAngle(kOne, kOne));
	EXPECT_EQ(16384, ComputeAcsVectorAngle(0, kOne));
	EXPECT_EQ(32768, ComputeAcsVectorAngle(-kOne, 0));
	EXPECT_EQ(40960, ComputeAcsVectorAngle(-kOne, -kOne));
	EXPECT_EQ(49152, ComputeAcsVectorAngle(0, -kOne));
	EXPECT_EQ(0, ComputeAcsVectorAngle(0, 0));
}

TEST(AcsOlderCompute, VectorAngleTruncatesTheQ16)
{
	// [Doruk-Aksoy] atan2(1, 1000) is 10.43 ACS units, and just below the x axis normalises near a full turn.
	EXPECT_EQ(10, ComputeAcsVectorAngle(1000, 1));
	EXPECT_EQ(65525, ComputeAcsVectorAngle(1000, -1));
}

TEST(AcsOlderCompute, WholeUnitsTruncateTowardZero)
{
	EXPECT_EQ(1, ComputeAcsWholeUnits(3 * kOne / 2));
	EXPECT_EQ(-1, ComputeAcsWholeUnits(-3 * kOne / 2));
	EXPECT_EQ(-1, ComputeAcsWholeUnits(-kOne));
	EXPECT_EQ(0, ComputeAcsWholeUnits(-1));
	EXPECT_EQ(40000, ComputeAcsWholeUnits(static_cast<int64_t>(40000) * kOne));
}

TEST(AcsOlderCompute, LineRepeatFlags)
{
	const uint32_t bit = 0x200;
	EXPECT_EQ(0x201u, ComputeLineRepeatFlags(0x1, 1, bit));
	EXPECT_EQ(0x1u, ComputeLineRepeatFlags(0x201, 0, bit));
	EXPECT_EQ(0x201u, ComputeLineRepeatFlags(0x201, -1, bit));
	EXPECT_EQ(0x1u, ComputeLineRepeatFlags(0x1, -1, bit));
}

TEST(AcsOlderCompute, SpawnRefusesNonActorsAndMonstersWithoutMonsters)
{
	EXPECT_TRUE(ComputeAcsSpawnAllowed(true, false, false));
	EXPECT_TRUE(ComputeAcsSpawnAllowed(true, false, true));
	EXPECT_TRUE(ComputeAcsSpawnAllowed(true, true, false));
	EXPECT_FALSE(ComputeAcsSpawnAllowed(true, true, true));
	EXPECT_FALSE(ComputeAcsSpawnAllowed(false, false, false));
}

TEST(AcsOlderCompute, ByteAngleWrapsAsDegrees)
{
	EXPECT_EQ(0u, ComputeAcsByteAngle(0));
	EXPECT_EQ(0x40000000u, ComputeAcsByteAngle(64));
	EXPECT_EQ(0xC0000000u, ComputeAcsByteAngle(-64));
	EXPECT_EQ(0x2C000000u, ComputeAcsByteAngle(300));
}

TEST(AcsOlderCompute, ClearsItemWithoutAKeepFlag)
{
	const uint32_t undroppable = 1 << 5, unclearable = 1 << 26;
	EXPECT_TRUE(ComputeClearsItem(0, undroppable | unclearable));
	EXPECT_TRUE(ComputeClearsItem(1 << 13, undroppable | unclearable));
	EXPECT_FALSE(ComputeClearsItem(undroppable, undroppable | unclearable));
	EXPECT_FALSE(ComputeClearsItem(unclearable | 1, undroppable | unclearable));
}

TEST(AcsOlderCompute, DepletesAsDepleteBy)
{
	EXPECT_FALSE(ComputeDepletes(10, 3));
	EXPECT_TRUE(ComputeDepletes(10, 10));
	EXPECT_TRUE(ComputeDepletes(10, 11));
	EXPECT_TRUE(ComputeDepletes(10, 0));
	EXPECT_TRUE(ComputeDepletes(0, 1));
	EXPECT_TRUE(ComputeDepletes(-2, 1));
}

TEST(AcsOlderCompute, HudLogColourTakesEveryTextColour)
{
	const int count = 26, untranslated = 11;
	EXPECT_EQ('A', ComputeHudLogColour(0, count, untranslated));
	EXPECT_EQ('K', ComputeHudLogColour(10, count, untranslated));
	EXPECT_EQ('-', ComputeHudLogColour(untranslated, count, untranslated));
	// [Doruk-Aksoy] Colours past yellow (cream, cyan, teal) logged in the normal colour before.
	EXPECT_EQ('O', ComputeHudLogColour(14, count, untranslated));
	EXPECT_EQ('Z', ComputeHudLogColour(25, count, untranslated));
	EXPECT_EQ('-', ComputeHudLogColour(26, count, untranslated));
	EXPECT_EQ('-', ComputeHudLogColour(-1, count, untranslated));
}

TEST(AcsOlderCompute, DecalUnitsWholeOrFixed)
{
	EXPECT_EQ(64 * kOne, ComputeDecalUnitsRaw(64, false));
	EXPECT_EQ(kOne / 2, ComputeDecalUnitsRaw(kOne / 2, true));
	EXPECT_EQ(-8 * kOne, ComputeDecalUnitsRaw(-8, false));
	// [Doruk-Aksoy] Whole units past 32767 no longer overflow a 32-bit shift.
	EXPECT_EQ(static_cast<int64_t>(40000) * kOne, ComputeDecalUnitsRaw(40000, false));
}

TEST(AcsOlderCompute, LightLayerAboveTheFirstPlaneBelow)
{
	// [Doruk-Aksoy] Layer 0 is the sector's own light above everything; planes 1 and 2 sit at 128 and 64.
	const int64_t planes[] = { 0, 128, 64 };
	const auto planeZ = [&](unsigned i) { return planes[i]; };
	EXPECT_EQ(0u, ComputeLightLayer(3, planeZ, 200));
	EXPECT_EQ(0u, ComputeLightLayer(3, planeZ, 128));
	EXPECT_EQ(1u, ComputeLightLayer(3, planeZ, 100));
	EXPECT_EQ(2u, ComputeLightLayer(3, planeZ, 10));
	EXPECT_EQ(0u, ComputeLightLayer(1, planeZ, 10));
}

// [Doruk-Aksoy] A solid 3D floor from 64 to 96 over a sector floor at 0 and under a ceiling at 256, and a non-solid one from 160 to 200.
const FloorSpan kSpans[] = { { false, 200, 160 }, { true, 96, 64 } };
const auto kSpan = [](unsigned i) { return kSpans[i]; };

TEST(AcsOlderCompute, FloorUnderTakesTheSolidFloorStoodOrSteppedOn)
{
	EXPECT_EQ(1, ComputeFloorUnder(2, kSpan, 0, 96, 24));
	EXPECT_EQ(1, ComputeFloorUnder(2, kSpan, 0, 120, 24));
	// [Doruk-Aksoy] Feet 20 below its top are within a 24-unit step, which UZDoom counts as standing on it.
	EXPECT_EQ(1, ComputeFloorUnder(2, kSpan, 0, 76, 24));
	EXPECT_EQ(-1, ComputeFloorUnder(2, kSpan, 0, 60, 24));
	// [Doruk-Aksoy] Feet 26 below its top are past the step.
	EXPECT_EQ(-1, ComputeFloorUnder(2, kSpan, 0, 70, 24));
	EXPECT_EQ(-1, ComputeFloorUnder(2, kSpan, 100, 120, 24));
	EXPECT_EQ(-1, ComputeFloorUnder(0, kSpan, 0, 120, 24));
}

TEST(AcsOlderCompute, CeilingOverTakesTheSolidFloorNearerTheHead)
{
	EXPECT_EQ(1, ComputeCeilingOver(2, kSpan, 256, 0, 56));
	EXPECT_EQ(-1, ComputeCeilingOver(2, kSpan, 256, 96, 152));
	EXPECT_EQ(-1, ComputeCeilingOver(2, kSpan, 60, 0, 56));
	EXPECT_EQ(-1, ComputeCeilingOver(0, kSpan, 256, 0, 56));
}

} // namespace

// [Doruk-Aksoy] UZDoom's `Floor_Stop(5031)` in the compact format: five arguments stacked, then 275 as a whole word.
TEST(AcsWideSpecial, FiveArgumentsAndASpecialPastAByteIsUZDooms)
{
	EXPECT_TRUE(ComputeIsWideSpecial(275, 5));
	EXPECT_TRUE(ComputeIsWideSpecial(276, 9));
	EXPECT_TRUE(ComputeIsWideSpecial(kFirstWideSpecial, 5));
	EXPECT_TRUE(ComputeIsWideSpecial(kLastWideSpecial, 5));
}

// [Doruk-Aksoy] GetTeamPlayerCount has one argument and another p-code after it, a small word or, in the compact format, several p-codes' bytes.
TEST(AcsWideSpecial, AnythingElseIsZandronumsTeamCount)
{
	EXPECT_FALSE(ComputeIsWideSpecial(275, 1));
	EXPECT_FALSE(ComputeIsWideSpecial(275, 4));
	EXPECT_FALSE(ComputeIsWideSpecial(88, 5));
	EXPECT_FALSE(ComputeIsWideSpecial(kFirstWideSpecial - 1, 5));
	EXPECT_FALSE(ComputeIsWideSpecial(kLastWideSpecial + 1, 5));
	EXPECT_FALSE(ComputeIsWideSpecial(0x010300A7, 6));
	EXPECT_FALSE(ComputeIsWideSpecial(-1, 5));
}
