// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/effects/computation/effects_compute.h"

#include <gtest/gtest.h>
#include <climits>
#include <cstring>

using namespace zx::effects;

namespace {

const int64_t U = 65536;

Mover Missile(int64_t z, int64_t height)
{
	Mover m;
	m.missile = true;
	m.z = z;
	m.height = height;
	return m;
}

LineFacts TwoSided(int64_t bottom, int64_t top)
{
	LineFacts l;
	l.open.bottom = bottom;
	l.open.top = top;
	return l;
}

} // namespace

TEST(EffectsCompute, ActionKindsByName)
{
	EXPECT_EQ(ComputeActionKind("A_FadeOut"), ActionKind::Plain);
	EXPECT_EQ(ComputeActionKind("a_fadeout"), ActionKind::Plain);
	EXPECT_EQ(ComputeActionKind("A_JumpIf"), ActionKind::Plain);
	EXPECT_EQ(ComputeActionKind("A_SpawnItemEx"), ActionKind::Spawner);
	EXPECT_EQ(ComputeActionKind("A_CustomMissile"), ActionKind::Spawner);
	EXPECT_EQ(ComputeActionKind("A_Countdown"), ActionKind::Countdown);
	EXPECT_EQ(ComputeActionKind("A_Die"), ActionKind::Die);
	EXPECT_EQ(ComputeActionKind("A_CheckSightOrRange"), ActionKind::Plain);
	EXPECT_EQ(ComputeActionKind("A_PlaySound"), ActionKind::Plain);
	EXPECT_EQ(ComputeActionKind("A_StopSound"), ActionKind::Plain);
	// [Doruk-Aksoy] A name that is a prefix of a listed one, or longer, is not that one.
	EXPECT_EQ(ComputeActionKind("A_Fade"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind("A_FadeOutX"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind("ACS_NamedExecuteAlways"), ActionKind::Script);
	EXPECT_EQ(ComputeActionKind("acs_namedexecutealways"), ActionKind::Script);
	EXPECT_EQ(ComputeActionKind("ACS_NamedExecute"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind("ACS_NamedExecuteWithResult"), ActionKind::Script);
	EXPECT_EQ(ComputeActionKind("ACS_NamedTerminate"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind(NULL), ActionKind::Refused);
}

TEST(EffectsCompute, GravityAndTokenActionsByName)
{
	EXPECT_EQ(ComputeActionKind("A_SetGravity"), ActionKind::Plain);
	EXPECT_EQ(ComputeActionKind("a_nogravity"), ActionKind::Plain);
	EXPECT_EQ(ComputeActionKind("A_GiveInventory"), ActionKind::Token);
	EXPECT_EQ(ComputeActionKind("A_JumpIfInventory"), ActionKind::Token);
	EXPECT_EQ(ComputeActionKind("A_JumpIfInTargetInventory"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind("A_CallSpecial"), ActionKind::Special);
	EXPECT_EQ(ComputeTokenArgs("A_GiveInventory").owner, 2);
	EXPECT_EQ(ComputeTokenArgs("a_takeinventory").owner, 3);
	EXPECT_EQ(ComputeTokenArgs("A_JumpIfInventory").owner, 3);
	EXPECT_EQ(ComputeTokenArgs("A_FadeOut").item, -1);
	EXPECT_EQ(ComputeTokenArgs(NULL).item, -1);
}

TEST(EffectsCompute, ATokenIsAConstantPlainInventoryOnItself)
{
	EXPECT_TRUE(ComputeTokenUsable(true, true, true, 0));
	EXPECT_FALSE(ComputeTokenUsable(false, true, true, 0));
	EXPECT_FALSE(ComputeTokenUsable(true, false, true, 0));
	EXPECT_FALSE(ComputeTokenUsable(true, true, false, 0));
	EXPECT_FALSE(ComputeTokenUsable(true, true, true, 2));
}

TEST(EffectsCompute, TokensGiveTakeAndReachAsInventoryDoes)
{
	EXPECT_EQ(ComputeTokenGive(0, 0, 1, false), 1);
	EXPECT_EQ(ComputeTokenGive(0, 5, 3, false), 5);
	EXPECT_EQ(ComputeTokenGive(0, 2, 0, false), 0);
	EXPECT_EQ(ComputeTokenGive(1, 1, 1, false), 1);
	EXPECT_EQ(ComputeTokenGive(2, 5, 4, false), 4);
	EXPECT_EQ(ComputeTokenGive(2, 1, 4, false), 3);
	EXPECT_EQ(ComputeTokenGive(4, 3, 4, true), 7);
	EXPECT_EQ(ComputeTokenGive(INT_MAX - 1, 5, 4, true), INT_MAX);
	EXPECT_EQ(ComputeTokenGive(3, -1, 4, false), 2);
	EXPECT_EQ(ComputeTokenTake(3, 0), 0);
	EXPECT_EQ(ComputeTokenTake(3, 3), 0);
	EXPECT_EQ(ComputeTokenTake(3, 1), 2);
	EXPECT_TRUE(ComputeTokenReached(1, 1, 1));
	EXPECT_FALSE(ComputeTokenReached(0, 1, 0));
	EXPECT_FALSE(ComputeTokenReached(1, 2, 2));
	EXPECT_TRUE(ComputeTokenReached(2, 2, 0));
	EXPECT_FALSE(ComputeTokenReached(1, 2, 0));
}

TEST(EffectsCompute, ScriptArgsByName)
{
	EXPECT_EQ(ComputeScriptArgs("ACS_NamedExecuteAlways").script, 0);
	EXPECT_EQ(ComputeScriptArgs("ACS_NamedExecute").script, -1);
	EXPECT_EQ(ComputeScriptArgs("acs_namedexecutealways").map, 1);
	EXPECT_EQ(ComputeScriptArgs("ACS_NamedExecuteWithResult").map, -1);
	EXPECT_EQ(ComputeScriptArgs("A_FadeOut").script, -1);
	EXPECT_EQ(ComputeScriptArgs(NULL).script, -1);
}

TEST(EffectsCompute, AScriptCallIsFixedByAConstantNameOnThisMap)
{
	const ScriptArgs always = { 0, 1 }, result = { 0, -1 };
	EXPECT_TRUE(ComputeScriptCallFixed(always, true, true, 0));
	EXPECT_FALSE(ComputeScriptCallFixed(always, false, true, 0));
	EXPECT_FALSE(ComputeScriptCallFixed(always, true, false, 0));
	EXPECT_FALSE(ComputeScriptCallFixed(always, true, true, 3));
	EXPECT_TRUE(ComputeScriptCallFixed(result, true, false, 0));
	EXPECT_FALSE(ComputeScriptCallFixed(result, false, false, 0));
}

TEST(EffectsCompute, SoundLoopArgsByName)
{
	const std::vector<LoopArg> play = ComputeSoundLoopArgs("a_playsound");
	ASSERT_EQ(play.size(), 2u);
	EXPECT_EQ(play[0].index, 1);
	EXPECT_EQ(play[0].bit, 256);
	EXPECT_EQ(play[1].index, 3);
	EXPECT_EQ(play[1].bit, 0);
	ASSERT_EQ(ComputeSoundLoopArgs("A_PlaySoundEx").size(), 1u);
	EXPECT_EQ(ComputeSoundLoopArgs("A_StartSound")[1].index, 2);
	EXPECT_EQ(ComputeSoundLoopArgs("A_StartSoundIfNotSame")[1].index, 3);
	EXPECT_TRUE(ComputeSoundLoopArgs("A_StopSound").empty());
	EXPECT_TRUE(ComputeSoundLoopArgs(NULL).empty());
}

TEST(EffectsCompute, AnArgLoopsByItsBitOrValueOrWhenNotConstant)
{
	const LoopArg flag = { 1, 256 }, toggle = { 3, 0 };
	EXPECT_TRUE(ComputeArgLoops(flag, false, 0));
	EXPECT_TRUE(ComputeArgLoops(flag, true, 256 | 2));
	EXPECT_FALSE(ComputeArgLoops(flag, true, 2));
	EXPECT_TRUE(ComputeArgLoops(toggle, true, 1));
	EXPECT_FALSE(ComputeArgLoops(toggle, true, 0));
}

TEST(EffectsCompute, AMoveInsideOneSubsectorSkipsItsTraceWithoutPolyobjects)
{
	EXPECT_TRUE(ComputeSkipsLineTrace(true, true, false));
	EXPECT_FALSE(ComputeSkipsLineTrace(false, true, false));
	EXPECT_FALSE(ComputeSkipsLineTrace(true, false, false));
	EXPECT_FALSE(ComputeSkipsLineTrace(true, true, true));
}

TEST(EffectsCompute, VerdictTakesTheFirstReasonInOrder)
{
	ClassFacts f;
	EXPECT_EQ(ComputeVerdict(f), Refusal::None);
	f.shootable = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::Shootable);
	f.windThrust = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::Pushed);
	f.computedScript = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::ComputedScript);
	f.loopingSound = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::LoopingSound);
	f.particleTrail = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::ParticleTrail);
	f.callsSpecial = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::SpecialCall);
	f.spawnsActor = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::SpawnsActor);
	f.refusedAction = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::Action);
	f.hasLights = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::Lights);
	f.nativeBase = true;
	EXPECT_EQ(ComputeVerdict(f), Refusal::NativeBase);
}

TEST(EffectsCompute, RefusalTexts)
{
	const Refusal all[] = { Refusal::NativeBase, Refusal::Lights, Refusal::Action, Refusal::SpawnsActor, Refusal::SpecialCall, Refusal::ParticleTrail, Refusal::LoopingSound, Refusal::ComputedScript, Refusal::Pushed, Refusal::Shootable, Refusal::SpawnsRefused };
	for (Refusal r : all) EXPECT_GT(std::strlen(ComputeRefusalText(r)), 0u);
	EXPECT_STREQ(ComputeRefusalText(Refusal::None), "");
}

TEST(EffectsCompute, AdoptableNeedsEveryCondition)
{
	EXPECT_TRUE(ComputeAdoptable(true, false, true, false));
	EXPECT_FALSE(ComputeAdoptable(false, false, true, false));
	EXPECT_FALSE(ComputeAdoptable(true, true, true, false));
	EXPECT_FALSE(ComputeAdoptable(true, false, false, false));
	EXPECT_FALSE(ComputeAdoptable(true, false, true, true));
}

TEST(EffectsCompute, ATracerNamesOnlyAClassThatFollowsPointers)
{
	EXPECT_FALSE(ComputeNamed(false, false, false, false, true));
	EXPECT_FALSE(ComputeNamed(false, false, false, true, false));
	EXPECT_TRUE(ComputeNamed(false, false, false, true, true));
	EXPECT_TRUE(ComputeNamed(true, false, false, false, false));
	EXPECT_TRUE(ComputeNamed(false, true, false, false, false));
	EXPECT_TRUE(ComputeNamed(false, false, true, false, false));
}

TEST(EffectsCompute, PointerArgumentsByAction)
{
	EXPECT_EQ(ComputePointerArg("A_SetScale"), 2);
	EXPECT_EQ(ComputePointerArg("a_setangle"), 2);
	EXPECT_EQ(ComputePointerArg("A_SetPitch"), 2);
	EXPECT_EQ(ComputePointerArg("A_SetRoll"), 2);
	EXPECT_EQ(ComputePointerArg("A_ScaleVelocity"), 1);
	EXPECT_EQ(ComputePointerArg("A_ChangeVelocity"), 4);
	EXPECT_EQ(ComputePointerArg("A_FadeOut"), -1);
	EXPECT_EQ(ComputePointerArg(NULL), -1);
}

TEST(EffectsCompute, DrawsApartWhenEligibleAndUnnamed)
{
	EXPECT_TRUE(ComputeDrawsApart(true, false));
	EXPECT_FALSE(ComputeDrawsApart(false, false));
	EXPECT_FALSE(ComputeDrawsApart(true, true));
}

TEST(EffectsCompute, AnActorWithAMaterialOfItsOwnIsKept)
{
	EXPECT_FALSE(ComputeOwnMaterial(0, 0, 0));
	EXPECT_FALSE(ComputeOwnMaterial(3, 0, 3));
	EXPECT_TRUE(ComputeOwnMaterial(2, 0, 3));
	EXPECT_TRUE(ComputeOwnMaterial(0, 0, 3));
	EXPECT_TRUE(ComputeOwnMaterial(3, 1, 3));
}

TEST(EffectsCompute, ACrashIsCalledOnTheFloorUnlessAMissileMovesThere)
{
	EXPECT_FALSE(ComputeCrashCalled(false, false, false));
	EXPECT_TRUE(ComputeCrashCalled(false, false, true));
	EXPECT_TRUE(ComputeCrashCalled(false, true, true));
	EXPECT_TRUE(ComputeCrashCalled(true, false, true));
	EXPECT_FALSE(ComputeCrashCalled(true, true, true));
	EXPECT_FALSE(ComputeCrashCalled(true, false, false));
}

TEST(EffectsCompute, OnlyAnUncrashedCorpseCrashes)
{
	EXPECT_TRUE(ComputeCrashes(false, true, false, false, false));
	EXPECT_TRUE(ComputeCrashes(false, false, true, false, false));
	EXPECT_FALSE(ComputeCrashes(false, false, false, false, false));
	EXPECT_FALSE(ComputeCrashes(true, true, false, false, false));
	EXPECT_FALSE(ComputeCrashes(false, true, false, true, false));
	EXPECT_FALSE(ComputeCrashes(false, true, false, false, true));
}

TEST(EffectsCompute, ARefusedSpawnRefusesItsSpawnersUpTheChain)
{
	// [Doruk-Aksoy] 0 spawns 1 spawns 2 (refused); 3 spawns 4; 5 and 6 spawn each other.
	std::vector<bool> eligible = { true, true, false, true, true, true, true };
	const std::vector<std::vector<size_t>> spawns = { { 1 }, { 2 }, {}, { 4 }, {}, { 6 }, { 5 } };
	ComputeRefuseSpawners(eligible, spawns);
	EXPECT_EQ(eligible, (std::vector<bool>{ false, false, false, true, true, true, true }));
}

TEST(EffectsCompute, EvictionsMakeRoomForOne)
{
	EXPECT_EQ(ComputeEvictions(0, 4), 0);
	EXPECT_EQ(ComputeEvictions(3, 4), 0);
	EXPECT_EQ(ComputeEvictions(4, 4), 1);
	EXPECT_EQ(ComputeEvictions(6, 4), 3);
}

TEST(EffectsCompute, ThePoolClosesUpOnceOneInEightIsDead)
{
	EXPECT_FALSE(ComputeCompactDue(0, 0));
	EXPECT_FALSE(ComputeCompactDue(8, 8));
	EXPECT_FALSE(ComputeCompactDue(8, 7));
	EXPECT_TRUE(ComputeCompactDue(8, 6));
	EXPECT_TRUE(ComputeCompactDue(3, 0));
}

TEST(EffectsCompute, HalfEmptyUpToHalfTheCap)
{
	EXPECT_TRUE(ComputeHalfEmpty(0, 8));
	EXPECT_TRUE(ComputeHalfEmpty(4, 8));
	EXPECT_FALSE(ComputeHalfEmpty(5, 8));
}

TEST(EffectsCompute, ABurstEvictsItselfNotWhatWasThereBefore)
{
	const int cap = 100;
	const int usual[] = { 40, 0, 0 };
	int live[] = { 40, 0, 0 };
	for (int n = 0; n < 1000; n++)
	{
		if (ComputeEvictions(live[0] + live[1] + live[2], cap) > 0)
			live[ComputeMostLive(3, [&](size_t i) { return live[i] - usual[i]; })]--;
		live[1 + n % 2]++;
	}
	EXPECT_EQ(live[0], 40);
	EXPECT_EQ(live[1] + live[2], 60);
	EXPECT_NEAR(live[1], live[2], 2);
}

TEST(EffectsCompute, TheCrowdedClassGivesUpItsOldest)
{
	const int live[] = { 3, 9, 9, 1 };
	const auto count = [&live](size_t i) { return live[i]; };
	EXPECT_EQ(ComputeMostLive(4, count), 1u);
	EXPECT_EQ(ComputeMostLive(1, count), 0u);
	const int cls[] = { 0, 1, 0, 1 };
	const auto isOne = [&cls](size_t i) { return cls[i] == 1; };
	EXPECT_EQ(ComputeNextMatch(0, 4, isOne), 1u);
	EXPECT_EQ(ComputeNextMatch(2, 4, isOne), 3u);
	EXPECT_EQ(ComputeNextMatch(4, 4, isOne), 4u);
}

TEST(EffectsCompute, OpeningIsTheHigherFloorAndLowerCeiling)
{
	Opening o = ComputeOpening(0, 128 * U, 16 * U, 96 * U);
	EXPECT_EQ(o.bottom, 16 * U);
	EXPECT_EQ(o.top, 96 * U);
	o = ComputeOpening(16 * U, 96 * U, 0, 128 * U);
	EXPECT_EQ(o.bottom, 16 * U);
	EXPECT_EQ(o.top, 96 * U);
}

TEST(EffectsCompute, LineHitWallsAndFlags)
{
	LineFacts wall;
	wall.oneSided = true;
	EXPECT_EQ(ComputeLineHit(wall, Missile(0, 8 * U)), LineHit::Block);
	LineFacts all = TwoSided(0, 128 * U);
	all.blockEverything = true;
	EXPECT_EQ(ComputeLineHit(all, Missile(0, 8 * U)), LineHit::Block);
	// [Doruk-Aksoy] ML_BLOCKING stops what walks and lets missiles through, ML_BLOCKPROJECTILE the other way round.
	LineFacts blocking = TwoSided(0, 128 * U);
	blocking.blocking = true;
	EXPECT_EQ(ComputeLineHit(blocking, Missile(0, 8 * U)), LineHit::Pass);
	Mover walker;
	walker.height = 8 * U;
	EXPECT_EQ(ComputeLineHit(blocking, walker), LineHit::Block);
	LineFacts proj = TwoSided(0, 128 * U);
	proj.blockProjectiles = true;
	EXPECT_EQ(ComputeLineHit(proj, Missile(0, 8 * U)), LineHit::Block);
	EXPECT_EQ(ComputeLineHit(proj, walker), LineHit::Pass);
}

TEST(EffectsCompute, LineHitHorizonVanishesUnlessSkyExplode)
{
	LineFacts h;
	h.oneSided = true;
	h.horizon = true;
	Mover m = Missile(0, 8 * U);
	EXPECT_EQ(ComputeLineHit(h, m), LineHit::Sky);
	m.skyExplode = true;
	EXPECT_EQ(ComputeLineHit(h, m), LineHit::Block);
	Mover walker;
	EXPECT_EQ(ComputeLineHit(h, walker), LineHit::Block);
}

TEST(EffectsCompute, LineHitMissileOpening)
{
	LineFacts l = TwoSided(16 * U, 96 * U);
	EXPECT_EQ(ComputeLineHit(l, Missile(16 * U, 8 * U)), LineHit::Pass);
	EXPECT_EQ(ComputeLineHit(l, Missile(88 * U, 8 * U)), LineHit::Pass);
	EXPECT_EQ(ComputeLineHit(l, Missile(15 * U, 8 * U)), LineHit::Block);
	EXPECT_EQ(ComputeLineHit(l, Missile(89 * U, 8 * U)), LineHit::Block);
	// [Doruk-Aksoy] Above a sky ceiling beyond it vanishes, below it strikes the upper wall, and +SKYEXPLODE always strikes.
	l.skyBeyond = true;
	l.skyCeiling = 96 * U;
	EXPECT_EQ(ComputeLineHit(l, Missile(96 * U, 8 * U)), LineHit::Sky);
	EXPECT_EQ(ComputeLineHit(l, Missile(92 * U, 8 * U)), LineHit::Block);
	Mover m = Missile(96 * U, 8 * U);
	m.skyExplode = true;
	EXPECT_EQ(ComputeLineHit(l, m), LineHit::Block);
}

TEST(EffectsCompute, LineHitWalkerStepsAndFits)
{
	LineFacts l = TwoSided(24 * U, 96 * U);
	Mover w;
	w.height = 16 * U;
	w.maxStep = 24 * U;
	w.onFloor = true;
	EXPECT_EQ(ComputeLineHit(l, w), LineHit::Pass);
	w.maxStep = 23 * U;
	EXPECT_EQ(ComputeLineHit(l, w), LineHit::Block);
	w.maxStep = 24 * U;
	w.onFloor = false;
	EXPECT_EQ(ComputeLineHit(l, w), LineHit::Block);
	// [Doruk-Aksoy] A step it may take still needs room above the new floor, and a gap at its height must fit it.
	w.onFloor = true;
	EXPECT_EQ(ComputeLineHit(TwoSided(24 * U, 32 * U), w), LineHit::Block);
	w.z = 30 * U;
	EXPECT_EQ(ComputeLineHit(TwoSided(0, 48 * U), w), LineHit::Pass);
	EXPECT_EQ(ComputeLineHit(TwoSided(0, 40 * U), w), LineHit::Block);
}

TEST(EffectsCompute, BackedFracStopsAUnitShort)
{
	EXPECT_EQ(ComputeBackedFrac(U / 2, 4 * U), U / 2 - U / 4);
	EXPECT_EQ(ComputeBackedFrac(U / 8, 4 * U), 0);
	EXPECT_EQ(ComputeBackedFrac(U / 2, 0), 0);
}

TEST(EffectsCompute, ZMoveAtRestDoesNothing)
{
	ZState s = { 0, 0 };
	EXPECT_EQ(ComputeZMove(s, U, false, 0, 128 * U, 8 * U, 0), PlaneHit::None);
	EXPECT_EQ(s.z, 0);
	EXPECT_EQ(s.velz, 0);
}

TEST(EffectsCompute, ZMoveMovesThenFalls)
{
	ZState s = { 64 * U, 2 * U };
	EXPECT_EQ(ComputeZMove(s, U, false, 0, 128 * U, 8 * U, 0), PlaneHit::None);
	EXPECT_EQ(s.z, 66 * U);
	EXPECT_EQ(s.velz, U);
	s = { 64 * U, 2 * U };
	EXPECT_EQ(ComputeZMove(s, U, true, 0, 128 * U, 8 * U, 0), PlaneHit::None);
	EXPECT_EQ(s.velz, 2 * U);
	// [Doruk-Aksoy] Stepping off a ledge at rest falls twice as fast its first tic.
	s = { 32 * U, 0 };
	EXPECT_EQ(ComputeZMove(s, U, false, 0, 128 * U, 8 * U, 32 * U), PlaneHit::None);
	EXPECT_EQ(s.velz, -2 * U);
	s = { 32 * U, 0 };
	EXPECT_EQ(ComputeZMove(s, U, false, 0, 128 * U, 8 * U, 0), PlaneHit::None);
	EXPECT_EQ(s.velz, -U);
}

TEST(EffectsCompute, ZMoveReachesFloorAndCeiling)
{
	ZState s = { 4 * U, -8 * U };
	EXPECT_EQ(ComputeZMove(s, U, false, 0, 128 * U, 8 * U, 0), PlaneHit::Floor);
	EXPECT_EQ(s.z, -4 * U);
	s = { 116 * U, 8 * U };
	EXPECT_EQ(ComputeZMove(s, U, true, 0, 128 * U, 8 * U, 0), PlaneHit::Ceiling);
	EXPECT_EQ(s.z, 124 * U);
}

TEST(EffectsCompute, PlaneBounceMirrorsAndScales)
{
	// [Doruk-Aksoy] A flat floor turns the fall upward, every part scaled by the factor.
	Vel3 v = ComputePlaneBounce(Vel3{ 4 * U, -2 * U, -10 * U }, 0, 0, U, U / 2);
	EXPECT_EQ(v.x, 2 * U);
	EXPECT_EQ(v.y, -U);
	EXPECT_EQ(v.z, 5 * U);
	// [Doruk-Aksoy] A ceiling's normal points down.
	v = ComputePlaneBounce(Vel3{ 0, 0, 6 * U }, 0, 0, -U, U);
	EXPECT_EQ(v.z, -6 * U);
}

TEST(EffectsCompute, AutoOff)
{
	const int hexen = ZX_EFFECT_BOUNCE_Walls | ZX_EFFECT_BOUNCE_Floors | ZX_EFFECT_BOUNCE_Ceilings;
	const int doom = hexen | ZX_EFFECT_BOUNCE_AutoOff;
	EXPECT_EQ(ComputeAutoOff(hexen, true, false, 0), hexen);
	EXPECT_EQ(ComputeAutoOff(doom, true, false, 2 * U), 0);
	EXPECT_EQ(ComputeAutoOff(doom | ZX_EFFECT_BOUNCE_Quiet, true, false, 2 * U), ZX_EFFECT_BOUNCE_Quiet);
	EXPECT_EQ(ComputeAutoOff(doom, true, false, 3 * U), doom);
	EXPECT_EQ(ComputeAutoOff(doom, true, true, 0), doom);
	EXPECT_EQ(ComputeAutoOff(doom, false, false, 0), 0);
	EXPECT_EQ(ComputeAutoOff(doom | ZX_EFFECT_BOUNCE_MBF, true, false, 0), doom | ZX_EFFECT_BOUNCE_MBF);
	const int floorOnly = hexen | ZX_EFFECT_BOUNCE_AutoOffFloorOnly;
	EXPECT_EQ(ComputeAutoOff(floorOnly, false, false, 0), floorOnly);
	EXPECT_EQ(ComputeAutoOff(floorOnly, true, false, 0), ZX_EFFECT_BOUNCE_AutoOffFloorOnly);
}

TEST(EffectsCompute, BounceSoundPick)
{
	EXPECT_EQ(ComputeBounceSound(true, false, ZX_EFFECT_BOUNCE_Quiet, false), BounceSound::Grenade);
	EXPECT_EQ(ComputeBounceSound(false, false, ZX_EFFECT_BOUNCE_NoWallSound, true), BounceSound::None);
	EXPECT_EQ(ComputeBounceSound(false, true, ZX_EFFECT_BOUNCE_NoWallSound, true), BounceSound::Bounce);
	EXPECT_EQ(ComputeBounceSound(false, true, ZX_EFFECT_BOUNCE_Quiet, false), BounceSound::None);
	EXPECT_EQ(ComputeBounceSound(false, false, ZX_EFFECT_BOUNCE_UseSeeSound, true), BounceSound::See);
	EXPECT_EQ(ComputeBounceSound(false, false, 0, false), BounceSound::Bounce);
	EXPECT_EQ(ComputeBounceSound(false, false, 0, true), BounceSound::WallBounce);
}

TEST(EffectsCompute, GroundFriction)
{
	int64_t x = 0x0fff, y = -0x0fff;
	ComputeGroundFriction(x, y, 0xe800);
	EXPECT_EQ(x, 0);
	EXPECT_EQ(y, 0);
	x = 4 * U;
	y = 0;
	ComputeGroundFriction(x, y, U / 2);
	EXPECT_EQ(x, 2 * U);
	EXPECT_EQ(y, 0);
	// [Doruk-Aksoy] Either part fast enough keeps both moving.
	x = 0;
	y = -0x1000;
	ComputeGroundFriction(x, y, U / 2);
	EXPECT_EQ(y, -0x800);
	x = 0x1000;
	y = 0;
	ComputeGroundFriction(x, y, U / 2);
	EXPECT_EQ(x, 0x800);
	x = -0x1000;
	ComputeGroundFriction(x, y, U / 2);
	EXPECT_EQ(x, -0x800);
	x = 0;
	y = 0x1000;
	ComputeGroundFriction(x, y, U / 2);
	EXPECT_EQ(y, 0x800);
}

TEST(EffectsCompute, AFirstTicScriptWaitsUnlessItsResultIsWanted)
{
	EXPECT_TRUE(ComputeDefersScript(false, 0, true));
	EXPECT_TRUE(ComputeDefersScript(false, kDeferredScriptArgs, true));
	EXPECT_FALSE(ComputeDefersScript(false, kDeferredScriptArgs + 1, true));
	EXPECT_FALSE(ComputeDefersScript(false, -1, true));
	EXPECT_FALSE(ComputeDefersScript(true, 0, true));
	EXPECT_FALSE(ComputeDefersScript(false, 0, false));
}

TEST(EffectsCompute, CompactingKeepsTheLivingInOrder)
{
	EXPECT_EQ(ComputeCompactedIndexes({}), std::vector<long>());
	EXPECT_EQ(ComputeCompactedIndexes({ false, true, false, true, false }), (std::vector<long>{ 0, -1, 1, -1, 2 }));
	EXPECT_EQ(ComputeCompactedIndexes({ true, true }), (std::vector<long>{ -1, -1 }));
}

TEST(EffectsCompute, AMissileAimedAtAPointerNeedsOne)
{
	EXPECT_EQ(ComputeSpawnAimArg("A_CustomMissile"), 4);
	EXPECT_EQ(ComputeSpawnAimArg("a_custommissile"), 4);
	EXPECT_EQ(ComputeSpawnAimArg("A_SpawnItemEx"), -1);
	EXPECT_EQ(ComputeSpawnAimArg(NULL), -1);
	EXPECT_TRUE(ComputeSpawnNeedsPointer(true, 0));
	EXPECT_TRUE(ComputeSpawnNeedsPointer(true, 1));
	EXPECT_FALSE(ComputeSpawnNeedsPointer(true, 2));
	EXPECT_FALSE(ComputeSpawnNeedsPointer(true, 2 | 8));
	EXPECT_TRUE(ComputeSpawnNeedsPointer(true, 3));
	EXPECT_TRUE(ComputeSpawnNeedsPointer(false, 2));
}

TEST(EffectsCompute, AnEffectThrustsOnlyItself)
{
	EXPECT_EQ(ComputeSelfSpecialTidArg(kSpecialThrustThing), 3);
	EXPECT_EQ(ComputeSelfSpecialTidArg(kSpecialThrustThingZ), 0);
	EXPECT_EQ(ComputeSelfSpecialTidArg(1), -1);
	EXPECT_TRUE(ComputeSelfSpecial(true, kSpecialThrustThingZ, true, 0));
	EXPECT_TRUE(ComputeSelfSpecial(true, kSpecialThrustThing, true, 0));
	EXPECT_FALSE(ComputeSelfSpecial(false, kSpecialThrustThingZ, true, 0));
	EXPECT_FALSE(ComputeSelfSpecial(true, 1, true, 0));
	EXPECT_FALSE(ComputeSelfSpecial(true, kSpecialThrustThingZ, false, 0));
	EXPECT_FALSE(ComputeSelfSpecial(true, kSpecialThrustThingZ, true, 5));
}

TEST(EffectsCompute, ASolidThreeDFloorRaisesTheFloorAboveItAndLowersTheCeilingBelowIt)
{
	const std::vector<XFloor> block = { { 16 * U, 48 * U } };
	XPlanes p = ComputeXFloorPlanes(60 * U, 8 * U, 0, 128 * U, {}, false);
	EXPECT_EQ(p.floorz, 0);
	EXPECT_EQ(p.ceilingz, 128 * U);
	EXPECT_EQ(p.floorIndex, -1);
	EXPECT_EQ(p.ceilingIndex, -1);
	p = ComputeXFloorPlanes(60 * U, 8 * U, 0, 128 * U, block, false);
	EXPECT_EQ(p.floorz, 48 * U);
	EXPECT_EQ(p.floorIndex, 0);
	EXPECT_EQ(p.ceilingz, 128 * U);
	p = ComputeXFloorPlanes(0, 8 * U, 0, 128 * U, block, false);
	EXPECT_EQ(p.floorz, 0);
	EXPECT_EQ(p.ceilingz, 16 * U);
	EXPECT_EQ(p.ceilingIndex, 0);
	p = ComputeXFloorPlanes(30 * U, 8 * U, 0, 128 * U, block, false);
	EXPECT_EQ(p.floorz, 48 * U);
	// [Doruk-Aksoy] Planes already nearer than the 3D floor stay.
	p = ComputeXFloorPlanes(70 * U, 8 * U, 64 * U, 128 * U, block, false);
	EXPECT_EQ(p.floorz, 64 * U);
	EXPECT_EQ(p.floorIndex, -1);
	p = ComputeXFloorPlanes(0, 8 * U, 0, 10 * U, block, false);
	EXPECT_EQ(p.ceilingz, 10 * U);
	EXPECT_EQ(p.ceilingIndex, -1);
}

TEST(EffectsCompute, AZeroHeightCountsAsOneUnitAndTheHighestThreeDFloorWins)
{
	const std::vector<XFloor> block = { { 16 * U, 48 * U } };
	EXPECT_EQ(ComputeXFloorPlanes(32 * U, 0, 0, 128 * U, block, false).floorz, 48 * U);
	const std::vector<XFloor> two = { { 0, 8 * U }, { 16 * U, 24 * U } };
	const XPlanes p = ComputeXFloorPlanes(64 * U, 8 * U, 0, 128 * U, two, false);
	EXPECT_EQ(p.floorz, 24 * U);
	EXPECT_EQ(p.floorIndex, 1);
}

TEST(EffectsCompute, ALineOpeningHalvesBottomPlusTop)
{
	// [Doruk-Aksoy] Halving -3 + 0 truncates to -1, where -3 + 3 / 2 gives -2, so a thing at -2 raw is nearer the bottom only by the latter.
	const std::vector<XFloor> block = { { -3, 0 } };
	EXPECT_EQ(ComputeXFloorPlanes(-2, 1, -100, 100, block, false).floorIndex, 0);
	EXPECT_EQ(ComputeXFloorPlanes(-2, 1, -100, 100, block, true).ceilingIndex, 0);
	EXPECT_EQ(ComputeXFloorPlanes(-2, 1, -100, 100, block, true).floorIndex, -1);
}

TEST(EffectsCompute, ASectorMovePicksPChangeSectorsMoves)
{
	const auto is = [](SectorMoves m, PlaneMove a, PlaneMove b) { return m.first == a && m.second == b; };
	EXPECT_TRUE(is(ComputeSectorMoves(0, -8, false), PlaneMove::FloorDrop, PlaneMove::None));
	EXPECT_TRUE(is(ComputeSectorMoves(0, 0, false), PlaneMove::FloorRaise, PlaneMove::None));
	EXPECT_TRUE(is(ComputeSectorMoves(1, -8, false), PlaneMove::CeilingLower, PlaneMove::None));
	EXPECT_TRUE(is(ComputeSectorMoves(1, 8, false), PlaneMove::CeilingRaise, PlaneMove::None));
	EXPECT_TRUE(is(ComputeSectorMoves(2, -8, false), PlaneMove::FloorDrop, PlaneMove::CeilingLower));
	EXPECT_TRUE(is(ComputeSectorMoves(2, 8, false), PlaneMove::FloorRaise, PlaneMove::CeilingRaise));
	EXPECT_TRUE(is(ComputeSectorMoves(3, 8, false), PlaneMove::None, PlaneMove::None));
	// [Doruk-Aksoy] A 3D floor's control sector moving its ceiling moves the floor of the sector holding it, and its floor that sector's ceiling.
	EXPECT_TRUE(is(ComputeSectorMoves(1, 0, true), PlaneMove::FloorRaise, PlaneMove::None));
	EXPECT_TRUE(is(ComputeSectorMoves(1, -8, true), PlaneMove::FloorDrop, PlaneMove::None));
	EXPECT_TRUE(is(ComputeSectorMoves(0, 0, true), PlaneMove::CeilingRaise, PlaneMove::None));
	EXPECT_TRUE(is(ComputeSectorMoves(2, -8, true), PlaneMove::CeilingLower, PlaneMove::None));
}

TEST(EffectsCompute, OnlyALinkedEffectInTheBlockmapOrMovingWithSectorsRides)
{
	EXPECT_FALSE(ComputeRides(true, true, false));
	EXPECT_TRUE(ComputeRides(true, true, true));
	EXPECT_TRUE(ComputeRides(true, false, false));
	EXPECT_FALSE(ComputeRides(false, false, true));
}

namespace {

RiderFacts Rider(int64_t z, int64_t oldFloorz, int64_t floorz, int64_t moveAmount)
{
	RiderFacts f;
	f.z = z;
	f.height = 16 * U;
	f.oldFloorz = oldFloorz;
	f.floorz = floorz;
	f.ceilingz = 128 * U;
	f.moveAmount = moveAmount;
	return f;
}

} // namespace

TEST(EffectsCompute, ALoweringFloorTakesARestingRiderAlongAsPITFloorDropDoes)
{
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, Rider(0, 0, 0, U)).z, 0);
	RiderFacts f = Rider(0, 0, -U, U);
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, -U);
	f.actLikeBridge = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 0);
	// [Doruk-Aksoy] A fast floor leaves a falling thing behind, unless the sector drops things or the thing moves with sectors.
	f = Rider(0, 0, -9 * U, 9 * U);
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 0);
	f.sectorFloorDrop = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, -9 * U);
	f = Rider(0, 0, -9 * U, 9 * U);
	f.moveWithSector = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, -9 * U);
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, Rider(32 * U, 0, -U, U)).z, 32 * U);
	f = Rider(0, 0, -U, U);
	f.velz = -U;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 0);
	EXPECT_FALSE(ComputeRide(PlaneMove::FloorDrop, f).crunch);
}

TEST(EffectsCompute, AFloatingRiderFollowsTheFloorOnlyFromItOrRelativeToIt)
{
	RiderFacts f = Rider(0, 0, -U, U);
	f.noGravity = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, -U);
	f.noLiftDrop = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 0);
	f = Rider(32 * U, 0, -U, U);
	f.noGravity = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 32 * U);
	f.relativeToFloor = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 31 * U);
	f.noLiftDrop = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 32 * U);
	f = Rider(32 * U, 0, -U, U);
	f.relativeToFloor = true;
	f.velz = U;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorDrop, f).z, 32 * U);
}

TEST(EffectsCompute, ARisingFloorLiftsWhatItReachesAndGrindsWhatTheCeilingStops)
{
	EXPECT_EQ(ComputeRide(PlaneMove::FloorRaise, Rider(0, 0, 0, U)).z, 0);
	RiderMove r = ComputeRide(PlaneMove::FloorRaise, Rider(0, 0, 32 * U, 32 * U));
	EXPECT_EQ(r.z, 32 * U);
	EXPECT_FALSE(r.crunch);
	r = ComputeRide(PlaneMove::FloorRaise, Rider(0, 0, 120 * U, 32 * U));
	EXPECT_EQ(r.z, 120 * U);
	EXPECT_TRUE(r.crunch);
	RiderFacts f = Rider(0, 0, 32 * U, 32 * U);
	f.actLikeBridge = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorRaise, f).z, 0);
	EXPECT_EQ(ComputeRide(PlaneMove::FloorRaise, Rider(64 * U, 0, 32 * U, 32 * U)).z, 64 * U);
	f = Rider(64 * U, 0, 32 * U, 32 * U);
	f.relativeToFloor = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorRaise, f).z, 64 * U);
	f.noGravity = true;
	EXPECT_EQ(ComputeRide(PlaneMove::FloorRaise, f).z, 96 * U);
}

TEST(EffectsCompute, ALoweringCeilingPushesDownAndGrindsAtTheFloor)
{
	RiderFacts f = Rider(0, 0, 0, 8 * U);
	f.ceilingz = 64 * U;
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingLower, f).z, 0);
	f.z = 60 * U;
	RiderMove r = ComputeRide(PlaneMove::CeilingLower, f);
	EXPECT_EQ(r.z, 48 * U);
	EXPECT_FALSE(r.crunch);
	f.actLikeBridge = true;
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingLower, f).z, 60 * U);
	f = Rider(0, 0, 0, 8 * U);
	f.ceilingz = 8 * U;
	r = ComputeRide(PlaneMove::CeilingLower, f);
	EXPECT_EQ(r.z, 0);
	EXPECT_TRUE(r.crunch);
	f.ceilingz = 16 * U;
	f.z = 4 * U;
	r = ComputeRide(PlaneMove::CeilingLower, f);
	EXPECT_EQ(r.z, 0);
	EXPECT_TRUE(r.crunch);
}

TEST(EffectsCompute, ARisingCeilingLiftsOnlyWhatItHeldUnderTheFloor)
{
	// [Doruk-Aksoy] Held 8 under the floor, its top 8 up, within the move of a ceiling at 16 or below.
	RiderFacts f = Rider(-8 * U, 0, 0, 8 * U);
	f.ceilingz = 12 * U;
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingRaise, f).z, -4 * U);
	f.ceilingz = 16 * U;
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingRaise, f).z, 0);
	f.noLiftDrop = true;
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingRaise, f).z, -8 * U);
	f = Rider(-8 * U, 0, 0, 8 * U);
	f.ceilingz = 64 * U;
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingRaise, f).z, -8 * U);
	f.ceilingz = 16 * U;
	f.actLikeBridge = true;
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingRaise, f).z, -8 * U);
	EXPECT_EQ(ComputeRide(PlaneMove::CeilingRaise, Rider(0, 0, 0, 8 * U)).z, 0);
	EXPECT_EQ(ComputeRide(PlaneMove::None, Rider(5, 0, 0, 8 * U)).z, 5);
}

namespace {

ScrollTouch Touch(int64_t x, int64_t y, int64_t floor, bool heightSec = false, int64_t water = 0)
{
	ScrollTouch t;
	t.scrollx = x;
	t.scrolly = y;
	t.floorHeight = floor;
	t.heightSec = heightSec;
	t.waterHeight = water;
	return t;
}

bool Is(Scroll s, int64_t x, int64_t y) { return s.x == x && s.y == y; }

} // namespace

TEST(EffectsCompute, ACarryingFloorCarriesWhatRestsOnItAsAActorTickDoes)
{
	EXPECT_TRUE(Is(ComputeTouchedScroll({}, 0, false, false, true), 0, 0));
	EXPECT_TRUE(Is(ComputeTouchedScroll({ Touch(0, 0, 0), Touch(2 * U, -U, 0) }, 0, false, false, true), 2 * U, -U));
	// [Doruk-Aksoy] Above a floor with no height sector, or floating over it, it is not carried.
	EXPECT_TRUE(Is(ComputeTouchedScroll({ Touch(2 * U, 0, 0) }, U, false, false, true), 0, 0));
	EXPECT_TRUE(Is(ComputeTouchedScroll({ Touch(2 * U, 0, 0) }, 0, true, false, true), 0, 0));
	// [Doruk-Aksoy] Under a deep-water sector's water it is, floating or not, and above that water not.
	EXPECT_TRUE(Is(ComputeTouchedScroll({ Touch(2 * U, 0, 0, true, 64 * U) }, 32 * U, true, false, true), 2 * U, 0));
	EXPECT_TRUE(Is(ComputeTouchedScroll({ Touch(2 * U, 0, 0, true, 64 * U) }, 64 * U, false, false, true), 0, 0));
	EXPECT_TRUE(Is(ComputeTouchedScroll({ Touch(2 * U, 0, 0, true, 64 * U) }, 32 * U, false, false, true), 2 * U, 0));
	// [Doruk-Aksoy] compat_boomscrollstrict skips a height sector whose water is below its floor.
	EXPECT_TRUE(Is(ComputeTouchedScroll({ Touch(2 * U, 0, 0, true, -8 * U) }, U, false, true, true), 0, 0));
}

TEST(EffectsCompute, NeighbouringCarriersAverageEachAxisTheyMoveOrAdd)
{
	const std::vector<ScrollTouch> two = { Touch(4 * U, 2 * U, 0), Touch(2 * U, 0, 0) };
	EXPECT_TRUE(Is(ComputeTouchedScroll(two, 0, false, false, true), 3 * U, 2 * U));
	EXPECT_TRUE(Is(ComputeTouchedScroll(two, 0, false, false, false), 6 * U, 2 * U));
	const std::vector<ScrollTouch> ys = { Touch(0, 4 * U, 0), Touch(0, 2 * U, 0) };
	EXPECT_TRUE(Is(ComputeTouchedScroll(ys, 0, false, false, true), 0, 3 * U));
}

TEST(EffectsCompute, AClassKeepsTheUserVariableBytesItAddsPastActor)
{
	const UserSpan none = ComputeUserSpan(900, 900);
	EXPECT_EQ(900u, none.offset);
	EXPECT_EQ(0u, none.size);
	const UserSpan two = ComputeUserSpan(912, 900);
	EXPECT_EQ(900u, two.offset);
	EXPECT_EQ(12u, two.size);
	// [Doruk-Aksoy] A size below the base (a native class's own) adds nothing.
	EXPECT_EQ(0u, ComputeUserSpan(800, 900).size);
}

TEST(EffectsCompute, ARecordMeasuresWaterWhereThereIsAnyOrItWasWet)
{
	EXPECT_FALSE(ComputeUpdatesWater(false, false, false, false, 0, 0));
	EXPECT_TRUE(ComputeUpdatesWater(false, true, false, false, 0, 0));
	EXPECT_TRUE(ComputeUpdatesWater(false, false, true, false, 0, 0));
	EXPECT_TRUE(ComputeUpdatesWater(false, false, false, true, 0, 0));
	// [Doruk-Aksoy] Out of the water into a dry sector, its levels drop to 0.
	EXPECT_TRUE(ComputeUpdatesWater(false, false, false, false, 3, 0));
	EXPECT_TRUE(ComputeUpdatesWater(false, false, false, false, 0, 2));
	// [Doruk-Aksoy] A NOINTERACTION actor's tic never measures it, wet or not.
	EXPECT_FALSE(ComputeUpdatesWater(true, true, true, true, 3, 3));
}
