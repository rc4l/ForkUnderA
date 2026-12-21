// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/weaponmove_compute.h"

#include <cstdint>

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

namespace {
const int64_t U = int64_t(1) << 16;
const int64_t kTop = 32 * U, kBottom = 128 * U;
}

TEST(WeaponMove, LowersBySpeedUnits)
{
	EXPECT_EQ(38 * U, ComputeLoweredWeaponY(32 * U, 6, false, kBottom));
	EXPECT_EQ(44 * U, ComputeLoweredWeaponY(32 * U, 12, false, kBottom));
	EXPECT_EQ(132 * U, ComputeLoweredWeaponY(120 * U, 12, false, kBottom));
}

TEST(WeaponMove, AnInstantSwitchGoesStraightToTheBottom)
{
	EXPECT_EQ(kBottom, ComputeLoweredWeaponY(32 * U, 6, true, kBottom));
}

TEST(WeaponMove, RaisesBySpeedUnitsAndStopsAtTheTop)
{
	EXPECT_EQ(122 * U, ComputeRaisedWeaponY(kBottom, 6, kTop));
	EXPECT_EQ(116 * U, ComputeRaisedWeaponY(kBottom, 12, kTop));
	EXPECT_EQ(kTop, ComputeRaisedWeaponY(38 * U, 6, kTop));
	EXPECT_EQ(kTop, ComputeRaisedWeaponY(36 * U, 6, kTop));
	// [Doruk-Aksoy] A negative speed moves it down, as UZDoom's subtraction does.
	EXPECT_EQ(134 * U, ComputeRaisedWeaponY(kBottom, -6, kTop));
}
