#include "weaponparams_compute.h"

#include <gtest/gtest.h>

TEST(WeaponParamsCompute, TracerTurnsByTheStepAndStopsAtTheTarget)
{
	const uint32_t step = 0x0e000000u;
	EXPECT_EQ(ComputeTracerTurn(0x10000000u, 0x10000000u, step), 0x10000000u);
	EXPECT_EQ(ComputeTracerTurn(0, 0x40000000u, step), step);
	EXPECT_EQ(ComputeTracerTurn(0, 0x08000000u, step), 0x08000000u);
	EXPECT_EQ(ComputeTracerTurn(0x40000000u, 0, step), 0x40000000u - step);
	EXPECT_EQ(ComputeTracerTurn(0x08000000u, 0, step), 0u);
	EXPECT_EQ(ComputeTracerTurn(0x01000000u, 0xf0000000u, step), 0xf3000000u);
	EXPECT_EQ(ComputeTracerTurn(0x01000000u, 0xf8000000u, step), 0xf8000000u);
}

TEST(WeaponParamsCompute, BfgSpraySparesTheShootersSpeciesAndTheShooter)
{
	EXPECT_FALSE(ComputeBfgSpraySkips(0, false, true, false));
	EXPECT_TRUE(ComputeBfgSpraySkips(0, true, true, false));
	EXPECT_FALSE(ComputeBfgSpraySkips(0, true, false, false));
	EXPECT_TRUE(ComputeBfgSpraySkips(0, false, false, true));
	EXPECT_FALSE(ComputeBfgSpraySkips(kBfgfHurtSource, false, false, true));
	EXPECT_TRUE(ComputeBfgSpraySkips(kBfgfHurtSource, true, true, true));
}

TEST(WeaponParamsCompute, SelectWeaponFallsBackToTheBestOnlyWithPriority)
{
	EXPECT_EQ(ComputeSelectWeapon(0, false, true, true), kSelectNothing);
	EXPECT_EQ(ComputeSelectWeapon(0, true, false, false), kSelectNothing);
	EXPECT_EQ(ComputeSelectWeapon(0, true, true, true), kSelectNamed);
	EXPECT_EQ(ComputeSelectWeapon(0, true, true, false), kSelectNothing);
	EXPECT_EQ(ComputeSelectWeapon(kSwfSelectPriority, true, false, false), kSelectBest);
	EXPECT_EQ(ComputeSelectWeapon(kSwfSelectPriority, true, true, false), kSelectBest);
	EXPECT_EQ(ComputeSelectWeapon(kSwfSelectPriority, true, true, true), kSelectNamed);
	EXPECT_EQ(ComputeSelectWeapon(kSwfSelectPriority, false, true, true), kSelectNothing);
}

TEST(WeaponParamsCompute, PunchPlaysItsMissSoundOrItsMeleeSoundOverTheWeapons)
{
	EXPECT_EQ(ComputePunchSound(false, true, true, false), kPunchSoundNone);
	EXPECT_EQ(ComputePunchSound(false, true, true, true), kPunchSoundMiss);
	EXPECT_EQ(ComputePunchSound(true, false, true, true), kPunchSoundNone);
	EXPECT_EQ(ComputePunchSound(true, true, true, true), kPunchSoundMelee);
	EXPECT_EQ(ComputePunchSound(true, true, false, true), kPunchSoundAttack);
}

TEST(WeaponParamsCompute, RailStopsAtNoPierceAStopRailsActorOrItsLimit)
{
	EXPECT_FALSE(ComputeRailHitStops(false, false, 0, 1));
	EXPECT_FALSE(ComputeRailHitStops(false, false, 0, 50));
	EXPECT_TRUE(ComputeRailHitStops(true, false, 0, 1));
	EXPECT_TRUE(ComputeRailHitStops(false, true, 0, 1));
	EXPECT_FALSE(ComputeRailHitStops(false, false, 2, 1));
	EXPECT_TRUE(ComputeRailHitStops(false, false, 2, 2));
	EXPECT_TRUE(ComputeRailHitStops(false, false, 2, 3));
	EXPECT_TRUE(ComputeRailHitStops(false, false, -1, 1));
}

TEST(WeaponParamsCompute, RailTrailIsExtendedOnlyWhenAParameterLeavesItsDefault)
{
	EXPECT_FALSE(ComputeRailgunExtended(0, false, 0, 1.0f, 1.0f, kRailDefaultSpiralOffset));
	EXPECT_TRUE(ComputeRailgunExtended(1, false, 0, 1.0f, 1.0f, kRailDefaultSpiralOffset));
	EXPECT_TRUE(ComputeRailgunExtended(0, true, 0, 1.0f, 1.0f, kRailDefaultSpiralOffset));
	EXPECT_TRUE(ComputeRailgunExtended(0, false, 35, 1.0f, 1.0f, kRailDefaultSpiralOffset));
	EXPECT_TRUE(ComputeRailgunExtended(0, false, 0, 2.0f, 1.0f, kRailDefaultSpiralOffset));
	EXPECT_TRUE(ComputeRailgunExtended(0, false, 0, 1.0f, 0.5f, kRailDefaultSpiralOffset));
	EXPECT_TRUE(ComputeRailgunExtended(0, false, 0, 1.0f, 1.0f, 0));
}

TEST(WeaponParamsCompute, BulletMissileTakesItsPuffAsThePointersItsFlagsName)
{
	EXPECT_EQ(ComputeBulletMissilePointers(0, false, false), 0);
	EXPECT_EQ(ComputeBulletMissilePointers(64, false, false), kBulletMissileTarget);
	EXPECT_EQ(ComputeBulletMissilePointers(128, false, false), kBulletMissileMaster);
	EXPECT_EQ(ComputeBulletMissilePointers(256, false, false), kBulletMissileTracer);
	EXPECT_EQ(ComputeBulletMissilePointers(64 | 128 | 256, false, false), kBulletMissileTarget | kBulletMissileMaster | kBulletMissileTracer);
	EXPECT_EQ(ComputeBulletMissilePointers(32, false, false), 0);
	EXPECT_EQ(ComputeBulletMissilePointers(32, true, false), kBulletMissileTarget);
	EXPECT_EQ(ComputeBulletMissilePointers(64, true, false), kBulletMissileMaster);
	EXPECT_EQ(ComputeBulletMissilePointers(128, true, false), kBulletMissileTracer);
	EXPECT_EQ(ComputeBulletMissilePointers(256, true, false), 0);
	EXPECT_EQ(ComputeBulletMissilePointers(64 | 128 | 256, false, true), 0);
}

TEST(WeaponParamsCompute, NoInteractPuffSitsAtTheTracesEndBeforeAWallOrOnTheActor)
{
	const int64_t unit = 65536;
	NoInteractPuff miss = ComputeNoInteractPuff(false, false, 100 * unit, false);
	EXPECT_EQ(miss.distance, 100 * unit);
	EXPECT_FALSE(miss.facesShooterSide);
	EXPECT_EQ(miss.updown, 2);
	EXPECT_FALSE(miss.hitThing);
	NoInteractPuff wall = ComputeNoInteractPuff(true, false, 100 * unit, true);
	EXPECT_EQ(wall.distance, 96 * unit);
	EXPECT_TRUE(wall.facesShooterSide);
	EXPECT_EQ(wall.updown, 0);
	EXPECT_FALSE(wall.hitThing);
	NoInteractPuff actor = ComputeNoInteractPuff(true, true, 100 * unit, false);
	EXPECT_EQ(actor.distance, 100 * unit);
	EXPECT_EQ(actor.updown, 2);
	EXPECT_TRUE(actor.hitThing);
	EXPECT_EQ(ComputeNoInteractPuff(true, true, 100 * unit, true).distance, 90 * unit);
}
