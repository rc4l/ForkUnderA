// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for SVC2_FUASETTHINGMASTER, whose view a MASTERNOSEE actor is left out of, its fields in the generator's order (protocolspec/spec.things.txt), whose dispatcher can't be linked.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

// [MGOOOOOO] No master is written as 0, as every Actor field that may be NULL is.
void WriteMaster(Wire &wire, int actor, int master)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASETTHINGMASTER);
	wire.w.WriteShort(actor);
	wire.w.WriteShort(master);
}

} // namespace

TEST(FuaSetThingMasterWire, IsAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(125, SVC2_FUASETTHINGMASTER);
	EXPECT_LT(SVC2_FUASETTHINGMASTER, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaSetThingMasterWire, GoldenAHatAndItsWearer)
{
	Wire wire;
	WriteMaster(wire, 0x0203, 1);
	const BYTE bytes[] = { 232, 125, 0x03, 0x02, 0x01, 0x00 };
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(FuaSetThingMasterWire, RoundTripsAMasterAndNone)
{
	for (int master : { 1, 40000, 0 })
	{
		Wire wire;
		WriteMaster(wire, 7, master);
		wire.openReader();
		wire.r.ReadByte();
		wire.r.ReadByte();
		EXPECT_EQ(7, wire.r.ReadShort() & 0xFFFF);
		EXPECT_EQ(master, wire.r.ReadShort() & 0xFFFF);
		EXPECT_EQ(wire.r.pbStreamEnd, wire.r.pbStream);
	}
}
