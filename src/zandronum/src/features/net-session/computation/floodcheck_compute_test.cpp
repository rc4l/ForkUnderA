// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-session/computation/floodcheck_compute.h"

#include <gtest/gtest.h>

using zx::net::ComputeTimeInstancesFlood;

TEST(FloodCheck, NoEarlierInstanceIsNoFlood)
{
	const int none[3] = { 0, 0, 0 };
	EXPECT_FALSE(ComputeTimeInstancesFlood(none, 1000));
}

TEST(FloodCheck, ASecondInstanceWithinSevenTicsFloods)
{
	const int last[3] = { 0, 0, 993 };
	EXPECT_TRUE(ComputeTimeInstancesFlood(last, 1000));
	const int earlier[3] = { 0, 0, 992 };
	EXPECT_FALSE(ComputeTimeInstancesFlood(earlier, 1000));
}

TEST(FloodCheck, AThirdInstanceWithinFortyTwoTicsFloods)
{
	const int two[3] = { 0, 958, 990 };
	EXPECT_TRUE(ComputeTimeInstancesFlood(two, 1000));
	const int spread[3] = { 0, 957, 990 };
	EXPECT_FALSE(ComputeTimeInstancesFlood(spread, 1000));
}

TEST(FloodCheck, AFourthInstanceWithinAHundredAndFiveTicsFloods)
{
	const int three[3] = { 895, 950, 990 };
	EXPECT_TRUE(ComputeTimeInstancesFlood(three, 1000));
	const int spread[3] = { 894, 950, 990 };
	EXPECT_FALSE(ComputeTimeInstancesFlood(spread, 1000));
}

// [Doruk-Aksoy] IPv4's whole 127/8 is loopback and nothing else is.
TEST(FloodCheck, IPv4LoopbackIsTheWhole127Block)
{
	const unsigned char none6[16] = {};
	const unsigned char local[4] = { 127, 0, 0, 1 }, other[4] = { 127, 3, 2, 9 }, lan[4] = { 192, 168, 1, 2 };
	EXPECT_TRUE(zx::net::ComputeIsLoopbackAddress(false, local, none6));
	EXPECT_TRUE(zx::net::ComputeIsLoopbackAddress(false, other, none6));
	EXPECT_FALSE(zx::net::ComputeIsLoopbackAddress(false, lan, none6));
}

// [Doruk-Aksoy] IPv6's ::1 and a mapped 127/8 address are loopback; ::, ::2, another mapped address and a global one are not.
TEST(FloodCheck, IPv6LoopbackIsColonColonOneOrAMapped127)
{
	const unsigned char v4[4] = { 127, 0, 0, 1 };
	const unsigned char one[16] = { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,1 };
	const unsigned char mapped[16] = { 0,0,0,0, 0,0,0,0, 0,0,0xff,0xff, 127,0,0,1 };
	const unsigned char any[16] = {};
	const unsigned char two[16] = { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,2 };
	const unsigned char mappedLan[16] = { 0,0,0,0, 0,0,0,0, 0,0,0xff,0xff, 192,168,1,2 };
	const unsigned char halfMapped[16] = { 0,0,0,0, 0,0,0,0, 0,0,0xff,0, 127,0,0,1 };
	const unsigned char global[16] = { 0x20,0x01,0x0d,0xb8, 0,0,0,0, 0,0,0,0, 0,0,0,1 };
	EXPECT_TRUE(zx::net::ComputeIsLoopbackAddress(true, v4, one));
	EXPECT_TRUE(zx::net::ComputeIsLoopbackAddress(true, v4, mapped));
	EXPECT_FALSE(zx::net::ComputeIsLoopbackAddress(true, v4, any));
	EXPECT_FALSE(zx::net::ComputeIsLoopbackAddress(true, v4, two));
	EXPECT_FALSE(zx::net::ComputeIsLoopbackAddress(true, v4, mappedLan));
	EXPECT_FALSE(zx::net::ComputeIsLoopbackAddress(true, v4, halfMapped));
	EXPECT_FALSE(zx::net::ComputeIsLoopbackAddress(true, v4, global));
}
