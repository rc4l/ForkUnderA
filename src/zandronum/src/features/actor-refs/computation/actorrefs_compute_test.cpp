// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <climits>
#include <cstddef>

#include "features/actor-refs/computation/actorrefs_compute.h"

using namespace zx::actorrefs;

TEST(ActorRefs, OnlyTidsAtOrBelowTheRefMaxAreReferences)
{
	EXPECT_TRUE(ComputeIsRef(-1073741824));
	EXPECT_TRUE(ComputeIsRef(INT_MIN));
	EXPECT_FALSE(ComputeIsRef(-1073741823));
	EXPECT_FALSE(ComputeIsRef(-490));
	EXPECT_FALSE(ComputeIsRef(-1));
	EXPECT_FALSE(ComputeIsRef(0));
	EXPECT_FALSE(ComputeIsRef(1));
	EXPECT_FALSE(ComputeIsRef(INT_MAX));
}

TEST(ActorRefs, ATidInTheReferenceRangeIsNeverGiven)
{
	EXPECT_EQ(ComputeGivenTid(-1073741829), 0);
	EXPECT_EQ(ComputeGivenTid(INT_MIN), 0);
	EXPECT_EQ(ComputeGivenTid(-490), -490);
	EXPECT_EQ(ComputeGivenTid(0), 0);
	EXPECT_EQ(ComputeGivenTid(9000), 9000);
}

TEST(ActorRefs, AReferenceMatchesOnlyItsActorAndATidEveryCarrier)
{
	const int ref = -1073741836;
	EXPECT_TRUE(ComputeTidMatches(ref, 0, true));
	EXPECT_TRUE(ComputeTidMatches(ref, 7, true));
	EXPECT_FALSE(ComputeTidMatches(ref, ref, false));
	EXPECT_TRUE(ComputeTidMatches(-12, -12, false));
	EXPECT_FALSE(ComputeTidMatches(-12, 0, true));
	EXPECT_TRUE(ComputeTidMatches(7, 7, false));
	EXPECT_FALSE(ComputeTidMatches(7, 8, true));
	EXPECT_TRUE(ComputeTidMatches(0, 0, false));
}

TEST(ActorRefs, EachKindWarnsOnceUntilTheListIsCleared)
{
	const char *warned[2];
	size_t count = 0;
	EXPECT_TRUE(ComputeWarnOnce("Thing_ChangeTID", warned, count, 2));
	EXPECT_FALSE(ComputeWarnOnce("Thing_ChangeTID", warned, count, 2));
	EXPECT_TRUE(ComputeWarnOnce("Spawn", warned, count, 2));
	EXPECT_EQ(count, 2u);
	EXPECT_TRUE(ComputeWarnOnce("A_SpawnItemEx", warned, count, 2));
	EXPECT_TRUE(ComputeWarnOnce("A_SpawnItemEx", warned, count, 2)) << "past capacity it warns rather than staying silent";
	EXPECT_EQ(count, 2u);
	count = 0;
	EXPECT_TRUE(ComputeWarnOnce("Thing_ChangeTID", warned, count, 2));
}

TEST(ActorRefs, NewRefGivesNoTidAndNoWarning)
{
	EXPECT_EQ(ComputeGivenTid(kNewRef), 0);
	EXPECT_FALSE(ComputeGivenTidWarns(kNewRef));
	EXPECT_TRUE(ComputeGivenTidWarns(zx::acshandles::kRefMax));
	EXPECT_FALSE(ComputeGivenTidWarns(-5)) << "a negative TID above the range is given";
	EXPECT_FALSE(ComputeGivenTidWarns(12));
}

TEST(ActorRefs, TempRefAsksForAReferenceAndNamesNoActor)
{
	EXPECT_TRUE(ComputeAsksForRef(kTempRef));
	EXPECT_TRUE(ComputeAsksForRef(kNewRef));
	EXPECT_FALSE(ComputeAsksForRef(0));
	EXPECT_FALSE(ComputeAsksForRef(12));
	EXPECT_FALSE(ComputeAsksForRef(zx::acshandles::kRefMax));
	EXPECT_EQ(kTempRef, -2146959360) << "the compilers' FUA_TEMPREF";
	EXPECT_EQ(ComputeGivenTid(kTempRef), 0);
	EXPECT_FALSE(ComputeGivenTidWarns(kTempRef));
	EXPECT_EQ(zx::acshandles::ComputeHandleSlot(-kTempRef), 0u) << "slot 0 is never given out";
	const int32_t ref = zx::acshandles::kRefMax - 7;
	EXPECT_EQ(ComputeSpawnResult(3, kTempRef, ref), ref);
	EXPECT_EQ(ComputeSpawnResult(0, kTempRef, ref), 0);
}

TEST(ActorRefs, TheSpawningSpecialsStartASpawnList)
{
	for (int special : { 134, 135, 136, 137, 139, 175, 178 })
		EXPECT_TRUE(ComputeSpecialSpawns(special)) << special;
	for (int special : { 0, 80, 138, 176, 177, 255 })
		EXPECT_FALSE(ComputeSpecialSpawns(special)) << special;
}

TEST(ActorRefs, OnlyTheCountingSpawnSpecialsTakeNewRef)
{
	EXPECT_EQ(ComputeNewRefArg(135), 3);
	EXPECT_EQ(ComputeNewRefArg(137), 3);
	EXPECT_EQ(ComputeNewRefArg(139), 3);
	EXPECT_EQ(ComputeNewRefArg(134), -1) << "Thing_Projectile's result says nothing of its actor";
	EXPECT_EQ(ComputeNewRefArg(80), -1);
}

TEST(ActorRefs, NewRefTurnsACountIntoTheLastSpawnsReference)
{
	const int32_t ref = zx::acshandles::kRefMax - 7;
	EXPECT_EQ(ComputeSpawnResult(3, kNewRef, ref), ref);
	EXPECT_EQ(ComputeSpawnResult(0, kNewRef, ref), 0) << "nothing spawned stays 0";
	EXPECT_EQ(ComputeSpawnResult(3, 12, ref), 3) << "a TID keeps the count";
	EXPECT_EQ(ComputeSpawnResult(1, 0, ref), 1);
}

TEST(ActorRefs, LastSpawnedCountsFromZeroOrTakesTheLast)
{
	EXPECT_EQ(ComputeLastSpawnedSlot(3, -1), 2);
	EXPECT_EQ(ComputeLastSpawnedSlot(3, -9), 2);
	EXPECT_EQ(ComputeLastSpawnedSlot(3, 0), 0);
	EXPECT_EQ(ComputeLastSpawnedSlot(3, 2), 2);
	EXPECT_EQ(ComputeLastSpawnedSlot(3, 3), -1);
	EXPECT_EQ(ComputeLastSpawnedSlot(0, -1), -1) << "an empty list has no last";
	EXPECT_EQ(ComputeLastSpawnedSlot(0, 0), -1);
}

TEST(ActorRefs, SettingAPointerNeedsAnActorAndOneOfItsThreePointers)
{
	for (int pointer : { kPointerTarget, kPointerMaster, kPointerTracer })
	{
		EXPECT_TRUE(ComputePointerChange(pointer, true, true, false, false, false).runs) << pointer;
		EXPECT_FALSE(ComputePointerChange(pointer, true, true, false, false, false).clears) << pointer;
		EXPECT_FALSE(ComputePointerChange(pointer, false, true, false, false, false).runs) << pointer;
	}
	for (int pointer : { 0, 1, kPointerTarget | kPointerMaster, 0x4000 })
	{
		const PointerChange none = ComputePointerChange(pointer, true, false, false, true, true);
		EXPECT_FALSE(none.runs || none.clears || none.joins) << pointer;
	}
}

TEST(ActorRefs, NoTargetOrTheActorItselfClearsThePointer)
{
	EXPECT_TRUE(ComputePointerChange(kPointerTarget, true, false, false, true, false).clears);
	EXPECT_TRUE(ComputePointerChange(kPointerMaster, true, true, true, true, true).clears);
	EXPECT_FALSE(ComputePointerChange(kPointerMaster, true, true, true, true, true).joins);
}

TEST(ActorRefs, OnlyAMonstersNewPlayerMasterChangesItsSide)
{
	EXPECT_TRUE(ComputePointerChange(kPointerMaster, true, true, false, true, true).joins);
	EXPECT_FALSE(ComputePointerChange(kPointerMaster, true, true, false, false, true).joins) << "not a monster";
	EXPECT_FALSE(ComputePointerChange(kPointerMaster, true, true, false, true, false).joins) << "not a player";
	EXPECT_FALSE(ComputePointerChange(kPointerTarget, true, true, false, true, true).joins);
	EXPECT_FALSE(ComputePointerChange(kPointerTracer, true, true, false, true, true).joins);
}
