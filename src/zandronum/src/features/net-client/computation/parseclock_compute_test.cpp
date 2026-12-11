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

TEST(ParseClock, APacketNotOffTheSocketReadsNow)
{
	EXPECT_EQ(1028u, ComputeParseClockMS(false, 1000, 1028)) << "a demo's packets have no arrival of their own";
}
