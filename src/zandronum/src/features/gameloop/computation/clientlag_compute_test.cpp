// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gameloop/computation/clientlag_compute.h"

#include <gtest/gtest.h>

using zx::gameloop::ComputeClientLagMessage;

TEST(ClientLag, NoClientShowsNothing)
{
	EXPECT_EQ(nullptr, ComputeClientLagMessage(false, true, true));
}

TEST(ClientLag, AClientWithNoLagShowsNothing)
{
	EXPECT_EQ(nullptr, ComputeClientLagMessage(true, false, false));
}

TEST(ClientLag, AServerLagComesBeforeTheClientsOwn)
{
	EXPECT_STREQ("Waiting for server...", ComputeClientLagMessage(true, true, false));
	EXPECT_STREQ("Waiting for server...", ComputeClientLagMessage(true, true, true));
}

TEST(ClientLag, TheClientsOwnLagInterruptsTheConnection)
{
	EXPECT_STREQ("CONNECTION INTERRUPTED!", ComputeClientLagMessage(true, false, true));
}
