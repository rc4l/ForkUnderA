// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-client/computation/parseclock_compute.h"

#include <gtest/gtest.h>

using zx::netclient::ComputeParseClockMS;

// [Doruk-Aksoy] Parsed at a take-back up to a tic after it arrived, a snapshot folded and timed its holds at the tic boundary.
TEST(ParseClock, ADatagramOffTheSocketReadsItsArrival)
{
	EXPECT_EQ(1000u, ComputeParseClockMS(true, 1000, 1028));
}

// [Doruk-Aksoy] A threaded client answered a ping only at its take-back, so the server read its ping up to a tic high and unlagged rewound too far.
TEST(ParseClock, APongEchoesTheServersTimeAdvancedByTheWaitHere)
{
	EXPECT_EQ(5020u, zx::netclient::ComputePongTime(5000, 1000, 1020));
	EXPECT_EQ(5000u, zx::netclient::ComputePongTime(5000, 1028, 1028)) << "parsed as it arrived, as an inline client's or a demo's";
	EXPECT_EQ(5010u, zx::netclient::ComputePongTime(5000, 0xFFFFFFFBu, 5)) << "the wait across a wrapped clock";
}

TEST(ParseClock, APacketNotOffTheSocketReadsNow)
{
	EXPECT_EQ(1028u, ComputeParseClockMS(false, 1000, 1028)) << "a demo's packets have no arrival of their own";
}
