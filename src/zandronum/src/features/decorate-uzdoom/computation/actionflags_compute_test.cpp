// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstdint>

#include "features/decorate-uzdoom/computation/actionflags_compute.h"

using namespace zx::decorateuzdoom;

TEST(ActionFlags, SawPuffKeepsItsHeightOnlyUnderNoRandomPuffZ)
{
	EXPECT_EQ(ComputeSawLineAttackFlags(0), 0);
	EXPECT_EQ(ComputeSawLineAttackFlags(kSfNoRandomPuffZ), kLafNoRandomPuffZ);
	// [Doruk-Aksoy] SF_STEALARMOR (128) and SF_NORANDOM (1) are not puff flags.
	EXPECT_EQ(ComputeSawLineAttackFlags(128 | 1), 0);
	EXPECT_EQ(ComputeSawLineAttackFlags(kSfNoRandomPuffZ | 128), kLafNoRandomPuffZ);
}

TEST(ActionFlags, OverrideTeleportsThroughNoTeleport)
{
	EXPECT_TRUE(ComputeTeleportRefused(true, 0));
	EXPECT_FALSE(ComputeTeleportRefused(true, kTfOverride));
	EXPECT_FALSE(ComputeTeleportRefused(false, 0));
	EXPECT_FALSE(ComputeTeleportRefused(false, kTfOverride));
}

TEST(ActionFlags, BlastChecksSightOnlyUnderOnlyVisibleThings)
{
	EXPECT_FALSE(ComputeBlastNeedsSight(0));
	// [Doruk-Aksoy] BF_USEAMMO, BF_DONTWARN, BF_AFFECTBOSSES and BF_NOIMPACTDAMAGE ask for no sight check.
	EXPECT_FALSE(ComputeBlastNeedsSight(1 | 2 | 4 | 8));
	EXPECT_TRUE(ComputeBlastNeedsSight(kBfOnlyVisibleThings));
	EXPECT_TRUE(ComputeBlastNeedsSight(kBfOnlyVisibleThings | 4));
}

TEST(ActionFlags, TeleportJumpsOnlyToAStateAndNeverUnderNoJump)
{
	EXPECT_TRUE(ComputeTeleportJumps(0, true));
	// [Doruk-Aksoy] A caller without a Teleport state still moves; it only skips the jump.
	EXPECT_FALSE(ComputeTeleportJumps(0, false));
	EXPECT_FALSE(ComputeTeleportJumps(kTfNoJump, true));
	EXPECT_TRUE(ComputeTeleportJumps(kTfOverride, true));
}

TEST(ActionFlags, TeleportSendsTheMoveUnlessTheCallersJumpCarriesIt)
{
	EXPECT_FALSE(ComputeTeleportSendsMove(true, true));
	EXPECT_TRUE(ComputeTeleportSendsMove(true, false));
	EXPECT_TRUE(ComputeTeleportSendsMove(false, true));
	EXPECT_TRUE(ComputeTeleportSendsMove(false, false));
}

TEST(ActionFlags, SensitiveZFailsOnlyAnActorThatWouldNotFit)
{
	const int64_t floor = 0, ceiling = 256 << 16, height = 56 << 16;
	// [Doruk-Aksoy] Without the flag the engine fits the actor in, so nothing fails.
	EXPECT_FALSE(ComputeTeleportMisfits(kTfUseSpotZ, 240 << 16, floor, ceiling, height));
	// [Doruk-Aksoy] At the spot's height, 240 + 56 passes the ceiling, and -8 is below the floor.
	EXPECT_TRUE(ComputeTeleportMisfits(kTfSensitiveZ | kTfUseSpotZ, 240 << 16, floor, ceiling, height));
	EXPECT_TRUE(ComputeTeleportMisfits(kTfSensitiveZ | kTfUseSpotZ, -(8 << 16), floor, ceiling, height));
	// [Doruk-Aksoy] Exactly touching the ceiling fits.
	EXPECT_FALSE(ComputeTeleportMisfits(kTfSensitiveZ | kTfUseSpotZ, ceiling - height, floor, ceiling, height));
	// [Doruk-Aksoy] Without TF_USESPOTZ the floor is the landing height, whatever the spot's own.
	EXPECT_FALSE(ComputeTeleportMisfits(kTfSensitiveZ, 240 << 16, floor, ceiling, height));
	EXPECT_TRUE(ComputeTeleportMisfits(kTfSensitiveZ, 0, floor, 40 << 16, height));
}
