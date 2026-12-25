// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/netrefs_compute.h"

#include <cstdint>

#include <gtest/gtest.h>

using namespace zx::actorrefs;
using zx::netsnapshot::SNAPGEN_GONE;
using zx::netsnapshot::SNAPGEN_PENDING;
using zx::netsnapshot::SNAPGEN_SAME;

TEST(NetRefs, AValueIsTheIdItsGenerationAndTheMark)
{
	EXPECT_EQ(ComputeNetRefValue(0x1234, 0x56), kNetRefMark | 0x561234);
	EXPECT_EQ(ComputeNetRefValue(7, 0), kNetRefMark | 7) << "generation 0 is still marked";
	EXPECT_EQ(ComputeNetRefValue(7, 0x1FF), kNetRefMark | 0xFF0007) << "the generation keeps eight bits";
	EXPECT_EQ(ComputeNetRefValue(0, 3), 0);
	EXPECT_EQ(ComputeNetRefValue(0x10000, 3), 0) << "past a net id's 16 bits";
}

TEST(NetRefs, TheIdComesBackFromAValueOrABareNetId)
{
	EXPECT_EQ(ComputeNetRefID(ComputeNetRefValue(0xFFFF, 0xFF)), 0xFFFFu);
	EXPECT_EQ(ComputeNetRefID(ComputeNetRefValue(65, 9)), 65u);
	EXPECT_EQ(ComputeNetRefID(65), 65u) << "GetNetID's bare id";
	EXPECT_EQ(ComputeNetRefID(0xFFFF), 0xFFFFu);
	EXPECT_EQ(ComputeNetRefID(0), 0u);
	EXPECT_EQ(ComputeNetRefID(-5), 0u) << "a TID";
	EXPECT_EQ(ComputeNetRefID(INT32_MIN), 0u) << "FUA_NEWREF";
	EXPECT_EQ(ComputeNetRefID(-(1 << 30) - 1), 0u) << "a ref";
	EXPECT_EQ(ComputeNetRefID(0x10000), 0u) << "generation bits without the mark";
	EXPECT_EQ(ComputeNetRefID(kNetRefMark << 1 | 7), 0u) << "a bit above the mark";
	EXPECT_EQ(ComputeNetRefID(kNetRefMark), 0u) << "a mark naming id 0";
}

TEST(NetRefs, OnlyAMarkedValueCarriesAGeneration)
{
	EXPECT_TRUE(ComputeNetRefMarked(ComputeNetRefValue(3, 0)));
	EXPECT_FALSE(ComputeNetRefMarked(3));
	EXPECT_FALSE(ComputeNetRefMarked(kNetRefMark));
	EXPECT_EQ(ComputeNetRefGen(ComputeNetRefValue(3, 200)), 200u);
	EXPECT_EQ(ComputeNetRefGen(ComputeNetRefValue(3, 0)), 0u);
}

TEST(NetRefs, TheMaskNamesFourArguments)
{
	EXPECT_TRUE(ComputeRefArgBit(1, 0));
	EXPECT_FALSE(ComputeRefArgBit(1, 1));
	EXPECT_TRUE(ComputeRefArgBit(0xA, 1));
	EXPECT_TRUE(ComputeRefArgBit(0xA, 3));
	EXPECT_FALSE(ComputeRefArgBit(0xA, 2));
	EXPECT_FALSE(ComputeRefArgBit(0x1F, 4)) << "a fifth bit names nothing";
	EXPECT_FALSE(ComputeRefArgBit(-1, -1));
}

TEST(NetRefs, OnlyAnOldActorTheSnapshotCarriesIsCheckedPerClient)
{
	EXPECT_FALSE(ComputeNetRefNeedsCheck(false, false)) << "legacy sends every actor to every client";
	EXPECT_FALSE(ComputeNetRefNeedsCheck(false, true));
	EXPECT_FALSE(ComputeNetRefNeedsCheck(true, true)) << "new, its enter perhaps in flight";
	EXPECT_TRUE(ComputeNetRefNeedsCheck(true, false));
}

TEST(NetRefs, AClientIsSentWhatItHoldsOrMayStillGet)
{
	const int32_t v = ComputeNetRefValue(70, 2);
	EXPECT_EQ(ComputeNetRefSent(v, false, false), v) << "no check";
	EXPECT_EQ(ComputeNetRefSent(v, true, true), v) << "held";
	EXPECT_EQ(ComputeNetRefSent(v, true, false), 0) << "an old actor this client does not hold";
}

TEST(NetRefs, ARefTravelsAsItsIdAndGeneration)
{
	const int32_t v = ComputeNetRefValue(300, 7);
	EXPECT_EQ(ComputeSentArgField(true, v), 300);
	EXPECT_EQ(ComputeSentGenField(true, v), 7);
	EXPECT_EQ(ComputeSentArgField(true, 0), 0) << "a ref this client does not hold";
	EXPECT_EQ(ComputeSentGenField(true, 0), 0);
	EXPECT_EQ(ComputeSentArgField(false, -3), -3) << "a plain argument as it is";
	EXPECT_EQ(ComputeSentGenField(false, v), 0) << "a plain argument has no generation";
	EXPECT_EQ(ComputeNetRefFromWire(300, 7), v);
	EXPECT_EQ(ComputeNetRefFromWire(300, 0), ComputeNetRefValue(300, 0)) << "generation 0 is still marked";
	EXPECT_EQ(ComputeNetRefFromWire(0, 7), 0);
	EXPECT_EQ(ComputeNetRefFromWire(-1, 7), 0);
	EXPECT_EQ(ComputeNetRefFromWire(0x10000, 7), 0);
	EXPECT_EQ(ComputeNetRefFromWire(300, -1), 0);
	EXPECT_EQ(ComputeNetRefFromWire(300, 0x100), 0);
}

TEST(NetRefs, AClientTakesTheFourFieldsByTheRefBits)
{
	EXPECT_EQ(ComputeRefMaskOf(true, false, true, false), 0x5);
	EXPECT_EQ(ComputeRefMaskOf(false, true, false, true), 0xA);
	EXPECT_EQ(ComputeRefMaskOf(false, false, false, false), 0);
	const int fields[4] = { 70, 7, 0, -3 }, gens[4] = { 2, 9, 0, 0 };
	int32_t sent[4];
	ComputeNetRefsFromWire(fields, gens, 0x5, sent);
	EXPECT_EQ(sent[0], ComputeNetRefValue(70, 2));
	EXPECT_EQ(sent[1], 7) << "a plain argument ignores its generation field";
	EXPECT_EQ(sent[2], 0);
	EXPECT_EQ(sent[3], -3);
}

TEST(NetRefs, ALineTravelsAsItsNumberPlusOne)
{
	EXPECT_EQ(ComputeLineToWire(-1), 0);
	EXPECT_EQ(ComputeLineToWire(-5), 0);
	EXPECT_EQ(ComputeLineToWire(0), 1);
	EXPECT_EQ(ComputeLineToWire(41), 42);
	EXPECT_EQ(ComputeLineFromWire(0), -1);
	EXPECT_EQ(ComputeLineFromWire(-7), -1);
	EXPECT_EQ(ComputeLineFromWire(1), 0);
	EXPECT_EQ(ComputeLineFromWire(42), 41);
}

TEST(NetRefs, ClientsSentTheSameArgumentsShareOneGroup)
{
	int32_t groups[kNetRefGroups][4];
	int count = 0;
	const int32_t held[4] = { 5, 0, 7, 42 }, missing[4] = { 0, 0, 7, 42 }, last[4] = { 5, 0, 7, 43 };
	EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, held), 0);
	EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, missing), 1);
	EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, held), 0) << "a second client holding the same actors";
	EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, missing), 1);
	EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, last), 2) << "the fourth argument differs alone";
	EXPECT_EQ(count, 3);
	EXPECT_EQ(groups[1][0], 0);
	EXPECT_EQ(groups[2][3], 43);
}

TEST(NetRefs, EverySetOfFourRefsHeldOrNotFitsTheGroups)
{
	int32_t groups[kNetRefGroups][4];
	int count = 0;
	for (int bits = 0; bits < 16; ++bits)
	{
		const int32_t sent[4] = { bits & 1, (bits >> 1) & 1, (bits >> 2) & 1, (bits >> 3) & 1 };
		EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, sent), bits);
	}
	const int32_t more[4] = { 9, 9, 9, 9 };
	EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, more), -1) << "full";
	EXPECT_EQ(count, kNetRefGroups);
	const int32_t again[4] = { 1, 1, 1, 1 };
	EXPECT_EQ(ComputeSentGroup(groups, count, kNetRefGroups, again), 15) << "a held set is still found when full";
}

TEST(NetRefs, AnArrivingValueFindsWaitsOrNamesNone)
{
	EXPECT_EQ(ComputeNetRefFate(true, SNAPGEN_SAME, false), kNetRefActor);
	EXPECT_EQ(ComputeNetRefFate(true, SNAPGEN_SAME, true), kNetRefActor);
	EXPECT_EQ(ComputeNetRefFate(false, SNAPGEN_SAME, true), kNetRefWaits) << "its mirror yet to enter";
	EXPECT_EQ(ComputeNetRefFate(false, SNAPGEN_SAME, false), kNetRefNone);
	EXPECT_EQ(ComputeNetRefFate(true, SNAPGEN_PENDING, true), kNetRefWaits) << "the holder is an older occupant";
	EXPECT_EQ(ComputeNetRefFate(true, SNAPGEN_PENDING, false), kNetRefNone);
	EXPECT_EQ(ComputeNetRefFate(true, SNAPGEN_GONE, true), kNetRefNone) << "the occupant it named left";
	EXPECT_EQ(ComputeNetRefFate(false, SNAPGEN_GONE, true), kNetRefNone);
}
