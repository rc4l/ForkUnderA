// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "mirrorcheck_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Doruk-Aksoy] A mirror runs spawners and range or sight checks, and neither when a parameter runs a special.
TEST(SnapshotMirrorCheck, AMirrorRunsSpawnersAndChecksWithSafeParameters)
{
	EXPECT_TRUE(ComputeMirrorRunsAction(true, false, true));
	EXPECT_TRUE(ComputeMirrorRunsAction(false, true, true));
	EXPECT_FALSE(ComputeMirrorRunsAction(false, false, true)) << "any other action";
	EXPECT_FALSE(ComputeMirrorRunsAction(true, false, false)) << "a spawner whose parameter runs a special";
	EXPECT_FALSE(ComputeMirrorRunsAction(false, true, false)) << "a check whose parameter runs a special";
}

// [Doruk-Aksoy] An actor takes every jump, a mirror only one to a chain that lands.
TEST(SnapshotMirrorCheck, AMirrorTakesAJumpOnlyToAChainThatLands)
{
	EXPECT_TRUE(ComputeMirrorTakesJump(false, true));
	EXPECT_TRUE(ComputeMirrorTakesJump(false, false)) << "an actor's own chain end is its own";
	EXPECT_TRUE(ComputeMirrorTakesJump(true, true));
	EXPECT_FALSE(ComputeMirrorTakesJump(true, false));
}
