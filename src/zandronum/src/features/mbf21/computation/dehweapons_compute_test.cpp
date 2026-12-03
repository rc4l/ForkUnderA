// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehweapons_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

TEST(DehWeapons, AWeaponWithoutAnAttackUsesNoAmmo)
{
	EXPECT_EQ(0, ComputeDehAmmoUse(kFireNone, 2, 1, 40));
}

TEST(DehWeapons, ConsumeAmmoKeepsTheClasssOwnAmmoUse)
{
	// [Doruk-Aksoy] The super shotgun's 2 and the BFG's 40 stay, where zeroing made A_ConsumeAmmo(0) fire for free.
	EXPECT_EQ(2, ComputeDehAmmoUse(kFireConsumeAmmo, 2, 0, 40));
	EXPECT_EQ(40, ComputeDehAmmoUse(kFireConsumeAmmo, 40, 0, 40));
}

TEST(DehWeapons, AVanillaAttackTakesItsTablesUseAndTheBfgItsCells)
{
	EXPECT_EQ(1, ComputeDehAmmoUse(kFireAttack, 7, 1, 40));
	EXPECT_EQ(40, ComputeDehAmmoUse(kFireAttack, 7, -1, 40));
}
