// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/itemflags_compute.h"

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

TEST(ItemFlags, DeathLowersTheWeaponUnlessNoDeathDeselect)
{
	EXPECT_TRUE(ComputeDropLowersWeapon(true, false));
	EXPECT_TRUE(ComputeDropLowersWeapon(true, true)) << "a living holder's switch still lowers it";
	EXPECT_TRUE(ComputeDropLowersWeapon(false, false));
	EXPECT_FALSE(ComputeDropLowersWeapon(false, true));
}

TEST(ItemFlags, DeadHoldersReadInputUnlessNoDeathInput)
{
	EXPECT_TRUE(ComputeReadsWeaponInput(true, false, false));
	EXPECT_TRUE(ComputeReadsWeaponInput(true, true, true)) << "the living always fire";
	EXPECT_TRUE(ComputeReadsWeaponInput(false, true, false));
	EXPECT_FALSE(ComputeReadsWeaponInput(false, true, true));
	EXPECT_FALSE(ComputeReadsWeaponInput(false, false, false)) << "the dead with no weapon read nothing";
}

TEST(ItemFlags, TeleportFreeze)
{
	EXPECT_EQ(ComputeTeleportFreezeTics(18, false), 18);
	EXPECT_EQ(ComputeTeleportFreezeTics(18, true), 0);
	EXPECT_EQ(ComputeTeleportFreezeTics(0, false), 0);
	EXPECT_EQ(ComputeTeleportFreezeTics(-5, false), 0) << "a negative time freezes for none";
	EXPECT_EQ(ComputeTeleportFreezeTics(35, false), 35);
}

TEST(ItemFlags, PowerupBlink)
{
	EXPECT_FALSE(ComputePowerupBlinkOff(129, 128, false)) << "above the threshold it never blinks";
	EXPECT_TRUE(ComputePowerupBlinkOff(128, 128, false));
	EXPECT_FALSE(ComputePowerupBlinkOff(120, 128, false)) << "the tics with bit 8 set are on";
	EXPECT_TRUE(ComputePowerupBlinkOff(7, 128, false));
	EXPECT_FALSE(ComputePowerupBlinkOff(7, 128, true)) << "NOSCREENBLINK keeps it on";
}

TEST(ItemFlags, DmflagsRemoveFlaggedItems)
{
	EXPECT_TRUE(ComputeDmflagsRemovesItem(true, false, true, false));
	EXPECT_FALSE(ComputeDmflagsRemovesItem(true, false, false, true));
	EXPECT_TRUE(ComputeDmflagsRemovesItem(false, true, false, true));
	EXPECT_FALSE(ComputeDmflagsRemovesItem(false, false, true, true));
	EXPECT_TRUE(ComputeDmflagsRemovesItem(true, true, true, true)) << "a megasphere is both";
}
