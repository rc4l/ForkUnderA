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

// [Doruk-Aksoy] An actor follows a jump with every action, a mirror only through its spawners, and not at all to a chain that ends.
TEST(SnapshotMirrorCheck, AMirrorFollowsAJumpOnlyToAChainThatLands)
{
	EXPECT_EQ(ComputeMirrorJump(false, true), SNAPJUMP_RUN);
	EXPECT_EQ(ComputeMirrorJump(false, false), SNAPJUMP_RUN) << "an actor's own chain end is its own";
	EXPECT_EQ(ComputeMirrorJump(true, true), SNAPJUMP_MIRROR);
	EXPECT_EQ(ComputeMirrorJump(true, false), SNAPJUMP_REFUSE);
}
