// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Wire tests for CLC_FUANETEVENT, a client's SendNetworkEvent, through the order client and server share (ComputeWriteNetEvent), and SVC2_FUAINTERFACEEVENT, the server's SendInterfaceEvent, in the generator's field order (protocolspec/spec.misc.txt).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // CLC_*, SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/zscript/computation/netevent_compute.h"

#include <gtest/gtest.h>
#include <cstring>
#include <string>

using zx::nettest::Wire;
using zs::NetEventCall;

namespace {

NetEventCall Call(const char *name, int a1, int a2, int a3, bool manual)
{
	NetEventCall call;
	call.Name = name;
	call.Args[0] = a1;
	call.Args[1] = a2;
	call.Args[2] = a3;
	call.IsManual = manual;
	return call;
}

// [rc4l] What CLIENTCOMMANDS_FuaNetEvent writes.
void WriteNetEvent(Wire &wire, uint16_t seq, const NetEventCall &call)
{
	wire.w.WriteByte(CLC_FUANETEVENT);
	zs::ComputeWriteNetEvent(wire.w, seq, call);
}

// [rc4l] What the generated FuaInterfaceEvent::BuildNetCommand writes, field by field.
void WriteInterfaceEvent(Wire &wire, const char *name, int a1, int a2, int a3)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAINTERFACEEVENT);
	wire.w.WriteString(name);
	wire.w.WriteLong(a1);
	wire.w.WriteLong(a2);
	wire.w.WriteLong(a3);
}

} // namespace

TEST(FuaNetEventWire, AreAppendedAfterTheLastExistingCommands)
{
	// [rc4l] The ids shipped before them keep their values, and they fit their bytes.
	EXPECT_EQ(CLC_SNAPSHOTACK + 1, CLC_FUANETEVENT);
	EXPECT_EQ(CLC_FUANETEVENT + 1, NUM_CLIENT_COMMANDS);
	EXPECT_LE(NUM_CLIENT_COMMANDS, 0x100);
	EXPECT_EQ(SVC2_FUAREMOVETHINGUSERLIGHT + 1, SVC2_FUAINTERFACEEVENT);
	EXPECT_EQ(SVC2_FUAINTERFACEEVENT + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
	EXPECT_EQ(NETWORK_ERRORCODE_WRONGZSTDDICTIONARY + 1, NETWORK_ERRORCODE_WRONGSCRIPTSCHEMA);
	EXPECT_EQ(NETWORK_ERRORCODE_WRONGSCRIPTSCHEMA + 1, NUM_NETWORK_ERRORCODES);
}

TEST(FuaNetEventWire, GoldenAManualPing)
{
	Wire wire;
	WriteNetEvent(wire, 0x0102, Call("ping", 7, -2, 0, true));
	const BYTE expected[] = {
		static_cast<BYTE>(CLC_FUANETEVENT),
		0x02, 0x01,                     // the sequence number
		'p', 'i', 'n', 'g', 0x00,       // the name
		7, 0, 0, 0,                     // args
		0xFE, 0xFF, 0xFF, 0xFF,
		0, 0, 0, 0,
		1,                              // typed by the player
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(FuaNetEventWire, RoundTripsEveryField)
{
	Wire wire;
	WriteNetEvent(wire, 0xFFFF, Call("open door", -2147483647 - 1, 2147483647, 99, false));
	wire.openReader();
	wire.r.ReadByte();
	uint16_t seq = 0;
	NetEventCall got;
	ASSERT_TRUE(zs::ComputeReadNetEvent(wire.r, seq, got));
	EXPECT_EQ(0xFFFF, seq);
	EXPECT_EQ("open door", got.Name);
	EXPECT_EQ(-2147483647 - 1, got.Args[0]);
	EXPECT_EQ(2147483647, got.Args[1]);
	EXPECT_EQ(99, got.Args[2]);
	EXPECT_FALSE(got.IsManual);
}

TEST(FuaNetEventWire, APacketCutAnywhereIsRefused)
{
	Wire wire;
	WriteNetEvent(wire, 5, Call("e", 1, 2, 3, true));
	for (size_t cut = 1; cut < wire.written(); cut++)
	{
		wire.openReader(cut);
		wire.r.ReadByte();
		uint16_t seq = 0;
		NetEventCall got;
		EXPECT_FALSE(zs::ComputeReadNetEvent(wire.r, seq, got)) << "cut at " << cut;
	}
}

TEST(FuaInterfaceEventWire, GoldenAndRoundTrip)
{
	Wire wire;
	WriteInterfaceEvent(wire, "pong", 8, -1, 0x01020304);
	const BYTE expected[] = {
		232, static_cast<BYTE>(SVC2_FUAINTERFACEEVENT),
		'p', 'o', 'n', 'g', 0x00,
		8, 0, 0, 0,
		0xFF, 0xFF, 0xFF, 0xFF,
		0x04, 0x03, 0x02, 0x01,
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
	wire.openReader();
	wire.r.ReadByte();
	wire.r.ReadByte();
	EXPECT_EQ(std::string("pong"), wire.r.ReadString());
	EXPECT_EQ(8, wire.r.ReadLong());
	EXPECT_EQ(-1, wire.r.ReadLong());
	EXPECT_EQ(0x01020304, wire.r.ReadLong());
	EXPECT_FALSE(wire.r.pbStream > wire.r.pbStreamEnd);
}
