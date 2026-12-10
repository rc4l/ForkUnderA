// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script network events' commands, outbox and the server's tests of them.
#include <gtest/gtest.h>
#include "features/zscript/computation/netevent_compute.h"

using namespace zs;

TEST(NetEventCommand, TakesANameAndUpToThreeIntegers)
{
	NetEventCall call;
	ASSERT_TRUE(ComputeEventCommand({ "ping", "3", "-4", "5", "6" }, call));
	EXPECT_EQ(call.Name, "ping");
	EXPECT_EQ(call.Args[0], 3);
	EXPECT_EQ(call.Args[1], -4);
	EXPECT_EQ(call.Args[2], 5);
	ASSERT_TRUE(ComputeEventCommand({ "pong", "7" }, call));
	EXPECT_EQ(call.Args[0], 7);
	EXPECT_EQ(call.Args[1], 0);
	EXPECT_EQ(call.Args[2], 0);
	EXPECT_FALSE(ComputeEventCommand({}, call));
	EXPECT_FALSE(ComputeEventCommand({ "" }, call));
}

TEST(NetEventFresh, ANewerSequenceIsFreshAcrossTheWrap)
{
	EXPECT_TRUE(ComputeNetEventFresh(0, 1));
	EXPECT_FALSE(ComputeNetEventFresh(5, 5));
	EXPECT_FALSE(ComputeNetEventFresh(5, 4));
	EXPECT_TRUE(ComputeNetEventFresh(0xFFFF, 1));
	EXPECT_FALSE(ComputeNetEventFresh(1, 0xFFFF));
}

TEST(NetEventAdmitted, APlayerMayKeepSixteenWaiting)
{
	EXPECT_TRUE(ComputeNetEventAdmitted(0));
	EXPECT_TRUE(ComputeNetEventAdmitted(NetEventsWaitingMax - 1));
	EXPECT_FALSE(ComputeNetEventAdmitted(NetEventsWaitingMax));
}

TEST(NetEventOutbox, EachEventGoesInFourPacketsInOrder)
{
	NetEventOutbox box;
	NetEventCall a, b;
	a.Name = "a";
	b.Name = "b";
	ASSERT_TRUE(box.Add(a));
	std::vector<NetEventOutbox::Item> packet = box.TakePacket();
	ASSERT_EQ(packet.size(), 1u);
	EXPECT_EQ(packet[0].Seq, 1);
	ASSERT_TRUE(box.Add(b));
	packet = box.TakePacket();
	ASSERT_EQ(packet.size(), 2u);
	EXPECT_EQ(packet[0].Call.Name, "a");
	EXPECT_EQ(packet[1].Seq, 2);
	box.TakePacket();
	packet = box.TakePacket();
	ASSERT_EQ(packet.size(), 2u);
	packet = box.TakePacket();
	ASSERT_EQ(packet.size(), 1u);
	EXPECT_EQ(packet[0].Call.Name, "b");
	EXPECT_TRUE(box.TakePacket().empty());
	EXPECT_EQ(box.Size(), 0u);
}

TEST(NetEventOutbox, AFullOutboxRefusesAndTheSequenceSkipsZero)
{
	NetEventOutbox box;
	NetEventCall call;
	for (size_t i = 0; i < NetEventOutbox::Held; i++) ASSERT_TRUE(box.Add(call));
	EXPECT_FALSE(box.Add(call));
	box.Clear();
	EXPECT_EQ(box.Size(), 0u);
	NetEventOutbox fresh;
	uint16_t last = 0;
	for (unsigned i = 0; i < 0xFFFF; i++)
	{
		fresh.Add(call);
		last = fresh.TakePacket().back().Seq;
		fresh.Clear();
	}
	EXPECT_EQ(last, 0xFFFF);
	fresh.Add(call);
	EXPECT_EQ(fresh.TakePacket().back().Seq, 1);
}
