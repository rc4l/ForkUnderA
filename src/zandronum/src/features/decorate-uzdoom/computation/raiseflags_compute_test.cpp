// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/raiseflags_compute.h"

using namespace zx::decorateuzdoom;

TEST(RaiseRules, NoFlagsCheckRoomAndKeepTheCorpsesSide)
{
	const RaiseRules r = ComputeRaiseRules(0, false, true);
	EXPECT_TRUE(r.checkPosition);
	EXPECT_FALSE(r.copyFriendliness);
}

TEST(RaiseRules, NoCheckPositionAndAClientSkipTheRoomCheck)
{
	EXPECT_FALSE(ComputeRaiseRules(kRfNoCheckPosition, false, false).checkPosition);
	EXPECT_FALSE(ComputeRaiseRules(0, true, false).checkPosition);
}

TEST(RaiseRules, TransferFriendlinessNeedsARaiser)
{
	EXPECT_TRUE(ComputeRaiseRules(kRfTransferFriendliness, false, true).copyFriendliness);
	EXPECT_FALSE(ComputeRaiseRules(kRfTransferFriendliness, false, false).copyFriendliness);
	EXPECT_TRUE(ComputeRaiseRules(kRfTransferFriendliness | kRfNoCheckPosition, false, true).copyFriendliness);
}
