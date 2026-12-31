// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUACONNECTCOOKIE, the cookie a server answers a connection request with.
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in server_SendCookie's order, since sv_main.cpp cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

TEST(ConnectCookieWire, IsAppendedAndMovesNoCommandAnOlderClientReads)
{
	EXPECT_EQ(123, SVC2_FUASETLINEPORTALTARGET);
	EXPECT_EQ(124, SVC2_FUACONNECTCOOKIE);
	EXPECT_LT(SVC2_FUACONNECTCOOKIE, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
	// [Doruk-Aksoy] An older client finds its "wrong version" refusal by the connection commands' ids, which end at SVC_HEADER.
	EXPECT_EQ(3, SVC_HEADER);
	EXPECT_EQ(232, SVC_EXTENDEDCOMMAND);
}

TEST(ConnectCookieWire, GoldenAnswer)
{
	Wire wire;
	wire.w.WriteByte(SVC_UNRELIABLEPACKET);
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUACONNECTCOOKIE);
	for (int i = 0; i < 16; i++)
		wire.w.WriteByte(0xF0 + i);
	const BYTE expected[] = {
		4, 232, 124,	// SVC_UNRELIABLEPACKET, SVC_EXTENDEDCOMMAND, SVC2_FUACONNECTCOOKIE
		0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7,
		0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF,
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}
