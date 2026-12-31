// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/player-leaving/computation/playerleaving_compute.h"

using namespace zx::playerleaving;

TEST(PlayerLeaving, NumbersAreTheOnesScriptsWereCompiledWith)
{
	EXPECT_EQ(kEvent, 1001);
	EXPECT_EQ(WHY_DISCONNECT, 0);
	EXPECT_EQ(WHY_SPECTATE, 1);
}

TEST(PlayerLeaving, PlayersAndDeadSpectatorsLeaveTheGame)
{
	EXPECT_TRUE(ComputeLeavesGame(false, false));
	EXPECT_TRUE(ComputeLeavesGame(true, true));
	EXPECT_FALSE(ComputeLeavesGame(true, false));
}

TEST(PlayerLeaving, TheEventNeedsABodyAndTheDecidingMachine)
{
	EXPECT_TRUE(ComputeRunsEvent(false, true, true));
	EXPECT_FALSE(ComputeRunsEvent(true, true, true));
	EXPECT_FALSE(ComputeRunsEvent(false, false, true));
	EXPECT_FALSE(ComputeRunsEvent(false, true, false));
}
