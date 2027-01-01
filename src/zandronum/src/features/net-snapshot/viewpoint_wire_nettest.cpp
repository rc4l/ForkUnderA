// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for CLC_VIEWPOINT, where a client looks from while that isn't its own living body, as CLIENTCOMMANDS_Viewpoint writes it and server_ProcessCommand reads it.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // CLC_*

#include <gtest/gtest.h>
#include <climits>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentView { bool away; int x, y, z; DWORD angle; };

void WriteView(Wire &wire, const SentView &v)
{
	wire.w.WriteByte(CLC_VIEWPOINT);
	wire.w.WriteByte(v.away);
	if (!v.away)
		return;
	wire.w.WriteLong(v.x);
	wire.w.WriteLong(v.y);
	wire.w.WriteLong(v.z);
	wire.w.WriteShort(v.angle >> 16);
}

// [MGOOOOOO] As the server reads it past the command's byte, zeros where nothing travels, false when it ran past the packet.
bool ReadView(BYTESTREAM_s &r, SentView &v)
{
	v.away = (r.ReadByte() == 1);
	v.x = v.away ? r.ReadLong() : 0;
	v.y = v.away ? r.ReadLong() : 0;
	v.z = v.away ? r.ReadLong() : 0;
	v.angle = v.away ? static_cast<DWORD>(r.ReadShort()) << 16 : 0;
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(FuaViewpointWire, IsAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(CLC_SNAPSHOTACK + 1, CLC_VIEWPOINT);
	EXPECT_EQ(CLC_VIEWPOINT + 1, NUM_CLIENT_COMMANDS);
}

TEST(FuaViewpointWire, GoldenAViewAndTheOwnBodyAgain)
{
	Wire wire;
	WriteView(wire, { true, -2, 0x01020304, 56, 0xC0010000u });
	WriteView(wire, { false, 7, 8, 9, 10 });
	const BYTE bytes[] = {
		CLC_VIEWPOINT, 1,
		0xFE, 0xFF, 0xFF, 0xFF,	// the place, in whole units
		0x04, 0x03, 0x02, 0x01,
		0x38, 0x00, 0x00, 0x00,
		0x01, 0xC0,				// the angle's upper half
		CLC_VIEWPOINT, 0,		// and nothing of a client back in its own body
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(FuaViewpointWire, RoundTripsEveryQuarterAndTheFarthestPlaces)
{
	for (DWORD angle : { 0u, 0x40000000u, 0x80000000u, 0xFFFF0000u })
	{
		const SentView sent = { true, INT_MIN, INT_MAX, -1, angle };
		SentView got{};
		Wire wire;
		WriteView(wire, sent);
		wire.openReader();
		wire.r.ReadByte();
		ASSERT_TRUE(ReadView(wire.r, got));
		EXPECT_EQ(wire.r.pbStreamEnd, wire.r.pbStream);
		EXPECT_TRUE(got.away);
		EXPECT_EQ(sent.x, got.x);
		EXPECT_EQ(sent.y, got.y);
		EXPECT_EQ(sent.z, got.z);
		EXPECT_EQ(sent.angle, got.angle);
	}
}

TEST(FuaViewpointWire, ACutPacketReadsAsShort)
{
	Wire wire;
	WriteView(wire, { true, 1, 2, 3, 0x40000000u });
	for (size_t n = 2; n < wire.written(); ++n)
	{
		SentView got{};
		wire.openReader(n);
		wire.r.ReadByte();
		EXPECT_FALSE(ReadView(wire.r, got)) << n;
	}
}
