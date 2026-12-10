// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/coop-info/computation/coopinfo_compute.h"

#include <gtest/gtest.h>

using namespace zx::coopinfo;

// [Doruk-Aksoy] A player camera (the player's own body, or a spied-on player) judges as before, and so does a scripted camera with no body behind it.
TEST(CoopInfo, JudgeIsTheCameraWhenItIsAPlayer)
{
	EXPECT_EQ(kJudgeCamera, ComputeCoopInfoJudge(true, true, true));
	EXPECT_EQ(kJudgeCamera, ComputeCoopInfoJudge(true, true, false));
	EXPECT_EQ(kJudgeCamera, ComputeCoopInfoJudge(true, false, false));
}

// [Doruk-Aksoy] A scripted camera (a map spot, a monster) has no team, so the console player's body judges.
TEST(CoopInfo, JudgeIsTheBodyUnderAScriptedCamera)
{
	EXPECT_EQ(kJudgeBody, ComputeCoopInfoJudge(true, false, true));
}

// [Doruk-Aksoy] With no camera every player in the game is listed, as before.
TEST(CoopInfo, NoCameraListsEveryone)
{
	EXPECT_EQ(kJudgeNobody, ComputeCoopInfoJudge(false, false, true));
	EXPECT_TRUE(ComputeCoopInfoListed(kJudgeNobody, false, false, false));
	EXPECT_TRUE(ComputeCoopInfoListed(kJudgeNobody, true, false, false));
}

// [Doruk-Aksoy] Under a camera judge a teammate is listed, anyone else only for a spectating camera.
TEST(CoopInfo, CameraListsTeammatesOrEveryoneForASpectator)
{
	EXPECT_TRUE(ComputeCoopInfoListed(kJudgeCamera, false, true, false));
	EXPECT_FALSE(ComputeCoopInfoListed(kJudgeCamera, false, false, false));
	EXPECT_TRUE(ComputeCoopInfoListed(kJudgeCamera, false, false, true));
	EXPECT_TRUE(ComputeCoopInfoListed(kJudgeCamera, true, true, false));
}

// [Doruk-Aksoy] Under a body judge the console player's own entry never shows, a monster camera included, which CheckLocalView lets through.
TEST(CoopInfo, BodyListsTeammatesButNeverTheConsolePlayer)
{
	EXPECT_TRUE(ComputeCoopInfoListed(kJudgeBody, false, true, false));
	EXPECT_FALSE(ComputeCoopInfoListed(kJudgeBody, false, false, false));
	EXPECT_TRUE(ComputeCoopInfoListed(kJudgeBody, false, false, true));
	EXPECT_FALSE(ComputeCoopInfoListed(kJudgeBody, true, true, false));
	EXPECT_FALSE(ComputeCoopInfoListed(kJudgeBody, true, true, true));
}
