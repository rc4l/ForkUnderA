// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/effects/computation/effects_compute.h"

#include <gtest/gtest.h>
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
	// [Doruk-Aksoy] A name that is a prefix of a listed one, or longer, is not that one.
	EXPECT_EQ(ComputeActionKind("A_Fade"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind("A_FadeOutX"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind("ACS_NamedExecuteAlways"), ActionKind::Refused);
	EXPECT_EQ(ComputeActionKind(NULL), ActionKind::Refused);
}

TEST(EffectsCompute, VerdictTakesTheFirstReasonInOrder)
{
	ClassFacts f;
	EXPECT_EQ(ComputeVerdict(f), Refusal::None);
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
	const Refusal all[] = { Refusal::NativeBase, Refusal::Lights, Refusal::Action, Refusal::SpawnsActor, Refusal::SpecialCall, Refusal::ParticleTrail, Refusal::SpawnsRefused };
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

TEST(EffectsCompute, DrawsApartWhenEligibleAndUnnamed)
{
	EXPECT_TRUE(ComputeDrawsApart(true, false));
	EXPECT_FALSE(ComputeDrawsApart(false, false));
	EXPECT_FALSE(ComputeDrawsApart(true, true));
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
