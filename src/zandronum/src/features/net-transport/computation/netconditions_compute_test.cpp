// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-transport/computation/netconditions_compute.h"

#include <gtest/gtest.h>

using namespace zx::nettransport;

TEST(ComputeFakeDelayMs, HalfOfThePingEachWayTheOddMillisecondOut)
{
	EXPECT_EQ(50, ComputeFakeDelayMs(100, true));
	EXPECT_EQ(50, ComputeFakeDelayMs(100, false));
	EXPECT_EQ(51, ComputeFakeDelayMs(101, true));
	EXPECT_EQ(50, ComputeFakeDelayMs(101, false));
	EXPECT_EQ(0, ComputeFakeDelayMs(0, true));
	EXPECT_EQ(0, ComputeFakeDelayMs(-20, false));
}

TEST(ComputeFakeJitterMs, NoJitterWaitsNothingAndLeavesTheGeneratorAlone)
{
	unsigned state = 7;
	EXPECT_EQ(ComputeFakeJitterMs(state, 0), 0);
	EXPECT_EQ(ComputeFakeJitterMs(state, -5), 0);
	EXPECT_EQ(state, 7u);
}

TEST(ComputeFakeJitterMs, JitterSpreadsOverItsWholeRangeTheSameWayEachRun)
{
	unsigned a = 0x2545F491u, b = 0x2545F491u;
	int lowest = 1000, highest = -1;
	for (int i = 0; i < 2000; i++)
	{
		const int ms = ComputeFakeJitterMs(a, 40);
		EXPECT_EQ(ms, ComputeFakeJitterMs(b, 40));
		lowest = ms < lowest ? ms : lowest;
		highest = ms > highest ? ms : highest;
	}
	EXPECT_EQ(lowest, 0);
	EXPECT_EQ(highest, 40);
}

TEST(ComputeConditionValue, AJoinTakesTheHeldValueAndAllElseTheLiveOne)
{
	EXPECT_EQ(100., ComputeConditionValue("100", true, 0.));
	EXPECT_EQ(2.5, ComputeConditionValue("2.5", true, 0.));
	EXPECT_EQ(0., ComputeConditionValue("100", false, 0.)) << "in a level without cheats";
	EXPECT_EQ(60., ComputeConditionValue(NULL, true, 60.)) << "a setting the gate doesn't hold";
}

TEST(ComputeFakeDrop, NoLossDropsNothingAndLeavesTheGeneratorAlone)
{
	unsigned state = 7;
	for (int i = 0; i < 100; i++) EXPECT_FALSE(ComputeFakeDrop(state, 0.f));
	EXPECT_EQ(7u, state);
}

TEST(ComputeFakeDrop, AllLossDropsEverything)
{
	unsigned state = 7;
	for (int i = 0; i < 100; i++) EXPECT_TRUE(ComputeFakeDrop(state, 100.f));
}

TEST(ComputeFakeDrop, ARateDropsAboutThatShareTheSameWayEachRun)
{
	unsigned a = 12345, b = 12345;
	int dropped = 0;
	for (int i = 0; i < 10000; i++)
	{
		const bool da = ComputeFakeDrop(a, 10.f);
		EXPECT_EQ(da, ComputeFakeDrop(b, 10.f));
		if (da) dropped++;
	}
	EXPECT_NEAR(1000, dropped, 150);
}

TEST(ComputeHoldPacket, PacketsGoInTheOrderHeldOnceDue)
{
	HeldPackets held;
	const unsigned char one[] = { 1, 2 }, two[] = { 3 }, addr[] = { 9, 9, 9 };
	ComputeHoldPacket(held, 1000, 50, one, 2, addr, 3);
	ComputeHoldPacket(held, 1010, 50, two, 1, addr, 3);
	HeldPacket out;
	EXPECT_FALSE(ComputeTakeDuePacket(held, 1049, out));
	ASSERT_TRUE(ComputeTakeDuePacket(held, 1050, out));
	EXPECT_EQ(std::vector<unsigned char>({ 1, 2 }), out.bytes);
	EXPECT_EQ(std::vector<unsigned char>({ 9, 9, 9 }), out.address);
	EXPECT_EQ(3, out.addressLength);
	EXPECT_FALSE(ComputeTakeDuePacket(held, 1059, out));
	ASSERT_TRUE(ComputeTakeDuePacket(held, 2000, out));
	EXPECT_EQ(std::vector<unsigned char>({ 3 }), out.bytes);
	EXPECT_FALSE(ComputeTakeDuePacket(held, 3000, out));
}

TEST(ComputeHoldPacket, ANegativeDelayGoesAtOnceAndEmptyPartsStayEmpty)
{
	HeldPackets held;
	ComputeHoldPacket(held, 500, -10, nullptr, 0, nullptr, 0);
	HeldPacket out;
	ASSERT_TRUE(ComputeTakeDuePacket(held, 500, out));
	EXPECT_TRUE(out.bytes.empty());
	EXPECT_TRUE(out.address.empty());
	EXPECT_EQ(0, out.addressLength);
}

TEST(ComputeTakeDuePacket, TheBytesComeOutOfTheQueueRatherThanBeingCopiedOutOfIt)
{
	// [Kaori-Chani] A payload too large for any small-buffer trick, so the queue owns a heap
	// buffer and taking it must hand that same buffer over.
	HeldPackets held;
	const std::vector<unsigned char> payload(1400, 0xA5);
	const unsigned char addr[] = { 9, 9, 9 };
	ComputeHoldPacket(held, 0, 0, payload.data(), (int)payload.size(), addr, 3);
	const unsigned char* queued = held.queue.front().bytes.data();
	HeldPacket out;
	ASSERT_TRUE(ComputeTakeDuePacket(held, 0, out));
	EXPECT_EQ(queued, out.bytes.data());
	EXPECT_EQ(payload, out.bytes);
	EXPECT_EQ(3, out.addressLength);
	EXPECT_TRUE(held.queue.empty());
}

TEST(ComputeAdmitDatagram, AFullQueueDropsTheNewest)
{
	HeldPackets held;
	const unsigned char byte = 1;
	EXPECT_TRUE(ComputeAdmitDatagram(held, 2));
	ComputeHoldPacket(held, 0, 0, &byte, 1, &byte, 1);
	EXPECT_TRUE(ComputeAdmitDatagram(held, 2));
	ComputeHoldPacket(held, 0, 0, &byte, 1, &byte, 1);
	EXPECT_FALSE(ComputeAdmitDatagram(held, 2));
	EXPECT_FALSE(ComputeAdmitDatagram(held, 0));
}
