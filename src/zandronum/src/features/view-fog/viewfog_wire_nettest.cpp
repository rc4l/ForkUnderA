// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUASETVIEWFOG, a whole view fog a server sends its clients, written in the generator's field order (protocolspec/spec.misc.txt) since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/view-fog/computation/viewfog_compute.h"

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <vector>

using zx::nettest::Wire;
using namespace zx::viewfog;

namespace {

const int F = kFixedOne;

// [Doruk-Aksoy] What SERVERCOMMANDS_FuaSetViewFog's generated BuildNetCommand writes, header first.
void WriteFog(Wire &wire, bool own, const FogWire &w)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASETVIEWFOG);
	wire.w.WriteBit(own);
	wire.w.WriteByte(w.state);
	wire.w.WriteLong(w.rgb);
	wire.w.WriteLong(w.start);
	wire.w.WriteLong(w.end);
	wire.w.WriteLong(w.toVscale);
	wire.w.WriteVariable(w.fadeLeft);
	wire.w.WriteByte(w.fade);
	wire.w.WriteLong(w.shape.vscale);
	wire.w.WriteByte(w.shape.centre);
	wire.w.WriteLong(w.shape.tid);
	wire.w.WriteByte(w.shape.curve);
	wire.w.WriteLong(w.shape.amplitude);
	wire.w.WriteLong(w.shape.scale);
	wire.w.WriteLong(w.shape.speed);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes, as cl_main.cpp's Execute builds it; false when it ran past the packet.
bool ReadFog(BYTESTREAM_s &r, bool &own, FogWire &w)
{
	own = r.ReadBit();
	w.state = r.ReadByte();
	w.rgb = (unsigned)r.ReadLong();
	w.start = r.ReadLong();
	w.end = r.ReadLong();
	w.toVscale = r.ReadLong();
	w.fadeLeft = r.ReadVariable();
	w.fade = r.ReadByte();
	w.shape.vscale = r.ReadLong();
	w.shape.centre = r.ReadByte();
	w.shape.tid = r.ReadLong();
	w.shape.curve = r.ReadByte();
	w.shape.amplitude = r.ReadLong();
	w.shape.scale = r.ReadLong();
	w.shape.speed = r.ReadLong();
	return !(r.pbStream > r.pbStreamEnd);
}

FogCall Call(int function, std::initializer_list<int> args)
{
	std::vector<int> a(args);
	return ComputeFogCall(function, a.data(), (int)a.size());
}

} // namespace

TEST(FuaViewFogWire, IsAppendedAfterTheLastExistingCommand)
{
	// [Doruk-Aksoy] Every id shipped before it keeps its value, and it fits the SVC2 byte.
	EXPECT_EQ(118, SVC2_FUAPLAYERITEMMODELDATA);
	EXPECT_EQ(119, SVC2_FUASETVIEWFOG);
	EXPECT_EQ(SVC2_FUASETVIEWFOG + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

// [Doruk-Aksoy] A player's own fog rolling in over 20 tics, the defaults for its shape.
TEST(FuaViewFogWire, GoldenOwnFogWithAFade)
{
	FogSlot slot;
	const int set[] = { 0x102030, 128 * F, 256 * F, 20 };
	ASSERT_TRUE(ComputeApplyFogCall(slot, ComputeFogCall(kSetViewFog, set, 4), 0));
	Wire wire;
	WriteFog(wire, true, ComputeFogWire(slot, 0));
	const BYTE expected[] = {
		232, 119,                   // SVC_EXTENDEDCOMMAND, SVC2_FUASETVIEWFOG
		0x03,                       // own 1, the fade's length 1 (bits 1, 0)
		1,                          // state: on
		0x30, 0x20, 0x10, 0x00,     // rgb
		0x00, 0x00, 0x80, 0x00,     // start 128.0
		0x00, 0x00, 0x00, 0x01,     // end 256.0
		0x00, 0x00, 0x01, 0x00,     // the vertical scale it fades to, 1.0
		20,                         // the fade's tics left, as a byte
		0,                          // the fade's style: roll
		0x00, 0x00, 0x01, 0x00,     // the next fade's vertical scale, 1.0
		0,                          // centre: view
		0x00, 0x00, 0x00, 0x00,     // tid
		0,                          // curve: smooth
		0x00, 0x00, 0x00, 0x00,     // churn amplitude
		0x00, 0x00, 0x40, 0x00,     // churn scale 64.0
		0x00, 0x00, 0x00, 0x00,     // churn speed
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

// [Doruk-Aksoy] Everyone's fog cleared at once sends no fade bytes.
TEST(FuaViewFogWire, GoldenOffForEveryone)
{
	Wire wire;
	WriteFog(wire, false, ComputeFogWire(FogSlot(), 0));
	ASSERT_EQ(2u + 1 + 1 + 4 * 4 + 0 + 1 + 4 + 1 + 4 + 1 + 4 * 3, wire.written());
	EXPECT_EQ(0x00, wire.buf[2]);   // [Doruk-Aksoy] own 0, no fade
	EXPECT_EQ(0, wire.buf[3]);      // [Doruk-Aksoy] state: off
}

// [Doruk-Aksoy] A server's slot read back on a client stands as the server's does, whatever the fade's width and style, own or everyone's.
TEST(FuaViewFogWire, RoundTripsIntoTheSameFog)
{
	for (int fade : { 0, 35, 700, 100000 })
		for (int own = 0; own < 2; own++)
		for (int style = 0; style < kFadeStyles; style++)
		{
			FogSlot server;
			ASSERT_TRUE(ComputeApplyFogCall(server, Call(kSetViewFogMode, { F / 2, kCentreActor, 77, kCurveExp }), 0));
			ASSERT_TRUE(ComputeApplyFogCall(server, Call(kSetViewFogChurn, { 12 * F, 48 * F, -F / 3 }), 0));
			ASSERT_TRUE(ComputeApplyFogCall(server, Call(kSetViewFog, { 0xabcdef, -64 * F, 4096 * F, fade, 0, style }), 0));
			Wire wire;
			WriteFog(wire, own != 0, ComputeFogWire(server, 0));
			wire.openReader();
			ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
			ASSERT_EQ(SVC2_FUASETVIEWFOG, wire.r.ReadByte());
			bool gotOwn = own == 0;
			FogWire got;
			ASSERT_TRUE(ReadFog(wire.r, gotOwn, got)) << fade;
			EXPECT_EQ(own != 0, gotOwn);
			FogSlot client;
			EXPECT_TRUE(ComputeApplyFogWire(client, got, 0));
			EXPECT_EQ(server.shape, client.shape);
			const FogLook a = ComputeFogLookAt(server, fade), b = ComputeFogLookAt(client, fade);
			EXPECT_EQ(a.start, b.start) << fade;
			EXPECT_EQ(a.end, b.end) << fade;
			EXPECT_EQ(a.vscale, b.vscale) << fade;
			EXPECT_EQ(a.r, b.r) << fade;
			EXPECT_EQ(a.density, b.density) << fade;
			EXPECT_EQ(style, got.fade);
		}
}

// [Doruk-Aksoy] Every cut short of the whole command reads past its end, so the generated parser never runs it.
TEST(FuaViewFogWire, ATruncatedPacketIsRefused)
{
	FogSlot slot;
	const int set[] = { 0xffffff, F, 2 * F, 700 };
	ASSERT_TRUE(ComputeApplyFogCall(slot, ComputeFogCall(kSetViewFog, set, 4), 0));
	Wire wire;
	WriteFog(wire, true, ComputeFogWire(slot, 0));
	const size_t full = wire.written();
	for (size_t cut = 2; cut < full; cut++)
	{
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		bool own = false;
		FogWire got;
		EXPECT_FALSE(ReadFog(wire.r, own, got)) << cut;
	}
}
