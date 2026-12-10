// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/zscript/computation/events_compute.h"

using namespace zs;

TEST(ComputeScriptEvent, NamesEachVirtualAndWhetherItIsSent)
{
	EXPECT_STREQ("OnRegister", ComputeScriptEvent(EV_OnRegister).Name);
	EXPECT_STREQ("NewGame", ComputeScriptEvent(EV_NewGame).Name);
	EXPECT_TRUE(ComputeScriptEvent(EV_WorldThingDamaged).Sent);
	EXPECT_FALSE(ComputeScriptEvent(EV_RenderOverlay).Sent);
	EXPECT_EQ(uint64_t(1) << 3, ComputeEventBit(EV_WorldLoaded));
}

TEST(ComputeUnsentEvents, ListsOnlyTheEventsFuaNeverSends)
{
	EXPECT_TRUE(ComputeUnsentEvents(0).empty());
	EXPECT_TRUE(ComputeUnsentEvents(ComputeEventBit(EV_WorldTick) | ComputeEventBit(EV_PlayerEntered)).empty());
	std::vector<std::string> unsent = ComputeUnsentEvents(ComputeEventBit(EV_WorldTick) | ComputeEventBit(EV_WorldLightning) | ComputeEventBit(EV_UiTick) | ComputeEventBit(EV_NetworkProcess));
	ASSERT_EQ(2u, unsent.size());
	EXPECT_EQ("UiTick", unsent[0]);
	EXPECT_EQ("NetworkProcess", unsent[1]);
}

TEST(ComputeHandlerInsertAt, AfterTheSameOrderAndBeforeAHigherOne)
{
	const int orders[] = { -5, 0, 0, 10 };
	EXPECT_EQ(0u, ComputeHandlerInsertAt(orders, 4, -6));
	EXPECT_EQ(3u, ComputeHandlerInsertAt(orders, 4, 0));
	EXPECT_EQ(3u, ComputeHandlerInsertAt(orders, 4, 9));
	EXPECT_EQ(4u, ComputeHandlerInsertAt(orders, 4, 10));
	EXPECT_EQ(0u, ComputeHandlerInsertAt(nullptr, 0, 3));
}

TEST(ComputeScriptConsolePlayer, AServerReadsItsLowestPlayerAndOthersTheirOwn)
{
	const bool ingame[] = { false, false, true, true };
	EXPECT_EQ(2, ComputeScriptConsolePlayer(ingame, 4, true, 0));
	EXPECT_EQ(3, ComputeScriptConsolePlayer(ingame, 4, false, 3));
	const bool empty[] = { false, false };
	EXPECT_EQ(0, ComputeScriptConsolePlayer(empty, 2, true, 1));
}
