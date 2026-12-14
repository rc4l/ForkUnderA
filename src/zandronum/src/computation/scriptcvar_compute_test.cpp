// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for scriptcvar_compute: whose user cvar GetCVar reads.

#include "scriptcvar_compute.h"

#include <gtest/gtest.h>

using zx::ComputeUserCVarPlayer;

TEST(ScriptCVarCompute, APlayerActivatorReadsItsOwn)
{
	EXPECT_EQ(ComputeUserCVarPlayer(3, false, 0), 3);
	EXPECT_EQ(ComputeUserCVarPlayer(3, true, 0), 3);
}

TEST(ScriptCVarCompute, AnActivatorWithoutAPlayerReadsTheLocalPlayersOffAndOnAClient)
{
	EXPECT_EQ(ComputeUserCVarPlayer(-1, false, 0), 0);
	EXPECT_EQ(ComputeUserCVarPlayer(-1, false, 5), 5);
}

TEST(ScriptCVarCompute, AServerHasNoLocalPlayerToRead)
{
	EXPECT_EQ(ComputeUserCVarPlayer(-1, true, 0), -1);
}
