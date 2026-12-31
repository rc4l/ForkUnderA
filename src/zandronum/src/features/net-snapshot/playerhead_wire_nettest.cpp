// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for SVC2_FUAPLAYERHEAD, what a dead player looks from once their body let go of them, its fields in the generator's order (protocolspec/spec.misc.txt), whose dispatcher can't be linked here.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

void WriteHead(Wire &wire, int player, int netID)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAPLAYERHEAD);
	wire.w.WriteByte(player);
	wire.w.WriteShort(netID);
}

} // namespace

TEST(FuaPlayerHeadWire, IsAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(126, SVC2_FUAPLAYERHEAD);
	EXPECT_LT(SVC2_FUAPLAYERHEAD, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaPlayerHeadWire, GoldenASkullOfTheSecondPlayer)
{
	Wire wire;
	WriteHead(wire, 1, 0x0203);
	const BYTE bytes[] = { 232, 126, 0x01, 0x03, 0x02 };
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(FuaPlayerHeadWire, RoundTripsTheHighestIdAndPlayer)
{
	Wire wire;
	WriteHead(wire, 63, 40000);
	wire.openReader();
	wire.r.ReadByte();
	wire.r.ReadByte();
	EXPECT_EQ(63, wire.r.ReadByte());
	EXPECT_EQ(40000, wire.r.ReadShort() & 0xFFFF);
	EXPECT_EQ(wire.r.pbStreamEnd, wire.r.pbStream);
}
