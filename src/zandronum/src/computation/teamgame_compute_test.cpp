// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "computation/teamgame_compute.h"

using namespace zx;

TEST(TeamGame, NoGameLineKeepsTheTeam)
{
	EXPECT_TRUE(ComputeTeamKept(kTeamGameUnset));
}

TEST(TeamGame, AnyOrTheRunningGameKeepsItForGood)
{
	EXPECT_EQ(ComputeTeamGameLine(kTeamGameUnset, true, false), 1);
	EXPECT_EQ(ComputeTeamGameLine(kTeamGameUnset, false, true), 1);
	EXPECT_EQ(ComputeTeamGameLine(0, false, true), 1);
	EXPECT_EQ(ComputeTeamGameLine(1, false, false), 1);
	EXPECT_TRUE(ComputeTeamKept(1));
}

TEST(TeamGame, OnlyOtherGamesDropTheTeam)
{
	EXPECT_EQ(ComputeTeamGameLine(kTeamGameUnset, false, false), 0);
	EXPECT_EQ(ComputeTeamGameLine(0, false, false), 0);
	EXPECT_FALSE(ComputeTeamKept(0));
}
