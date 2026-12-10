// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "displayplayer_compute.h"

using namespace zx::netclient;

namespace {

// [rc4l] Which of `packets` packets carry `viewing`, each carried one noted as sent.
std::string Carried(DisplayPlayerRepeat &repeat, int viewing, unsigned packets)
{
	std::string out;
	for (unsigned i = 0; i < packets; i++)
	{
		const bool due = repeat.Due(viewing);
		if (due) repeat.Sent(viewing);
		out += due ? '1' : '0';
	}
	return out;
}

} // namespace

TEST(DisplayPlayerRepeat, ASentChangeGoesInThreeMorePacketsThenEveryThirtyFifth)
{
	DisplayPlayerRepeat repeat;
	repeat.Sent(2);
	EXPECT_EQ("111", Carried(repeat, 2, 3));
	const std::string period = std::string(34, '0') + "1";
	EXPECT_EQ(period + period, Carried(repeat, 2, 70));
}

TEST(DisplayPlayerRepeat, AViewNeverAnnouncedGoesInFourPackets)
{
	DisplayPlayerRepeat repeat;
	EXPECT_EQ("11110", Carried(repeat, 0, 5));
	EXPECT_EQ("11110", Carried(repeat, 3, 5));
}

TEST(DisplayPlayerRepeat, TheSamePlayerSentAgainOnlyRestartsTheRefresh)
{
	DisplayPlayerRepeat repeat;
	repeat.Sent(1);
	EXPECT_EQ("111", Carried(repeat, 1, 3));
	EXPECT_EQ(std::string(20, '0'), Carried(repeat, 1, 20));
	repeat.Sent(1);
	EXPECT_EQ(std::string(34, '0') + "1", Carried(repeat, 1, 35));
}
