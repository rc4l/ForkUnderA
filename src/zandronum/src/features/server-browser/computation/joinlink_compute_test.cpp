// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/server-browser/computation/joinlink_compute.h"

#include <gtest/gtest.h>

using namespace zx;

TEST(ComputeAsksToPlay, ALinkAsksForAPlayerItLeftSpectating)
{
	EXPECT_TRUE(ComputeAsksToPlay(true, true));
}

TEST(ComputeAsksToPlay, APlayerAlreadyInTheGameIsNotAskedFor)
{
	EXPECT_FALSE(ComputeAsksToPlay(true, false));
}

TEST(ComputeAsksToPlay, AJoinFromTheServerBrowserStaysAsItLanded)
{
	EXPECT_FALSE(ComputeAsksToPlay(false, true));
	EXPECT_FALSE(ComputeAsksToPlay(false, false));
}
