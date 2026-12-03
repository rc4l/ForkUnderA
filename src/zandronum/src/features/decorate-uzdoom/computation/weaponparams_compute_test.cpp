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
