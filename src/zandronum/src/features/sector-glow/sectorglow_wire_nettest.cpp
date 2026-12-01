// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETSECTORGLOW, each plane's own glow colour and height (features/sector-glow).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentGlow { int sector; unsigned floorColor; float floorHeight; unsigned ceilingColor; float ceilingHeight; };

void WriteGlow(Wire &wire, const SentGlow &g) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETSECTORGLOW);
	wire.w.WriteLong(g.sector);
	wire.w.WriteLong(static_cast<int>(g.floorColor));
	wire.w.WriteFloat(g.floorHeight);
	wire.w.WriteLong(static_cast<int>(g.ceilingColor));
	wire.w.WriteFloat(g.ceilingHeight);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadGlow(BYTESTREAM_s &r, SentGlow &g) {
	g.sector = r.ReadLong();
	g.floorColor = static_cast<unsigned>(r.ReadLong());
	g.floorHeight = r.ReadFloat();
	g.ceilingColor = static_cast<unsigned>(r.ReadLong());
	g.ceilingHeight = r.ReadFloat();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(SectorGlowWire, IsAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before it keep their values, and it fits the SVC2 byte.
	EXPECT_EQ(98, SVC2_SETSECTORDAMAGE);
	EXPECT_EQ(99, SVC2_SETSECTORGLOW);
	EXPECT_EQ(SVC2_SETSECTORGLOW + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(SectorGlowWire, GoldenARedFloorAndANoGlowCeiling) {
	Wire wire;
	WriteGlow(wire, { 0x0102, 0x00ff0000u, 1.0f, 0xffffffffu, 0.0f });
	const BYTE expected[] = {
		232, 99,                       // SVC_EXTENDEDCOMMAND, SVC2_SETSECTORGLOW
		0x02, 0x01, 0x00, 0x00,        // the sector
		0x00, 0x00, 0xff, 0x00,        // the floor's colour, red
		0x00, 0x00, 0x80, 0x3f,        // its height, 1.0f
		0xff, 0xff, 0xff, 0xff,        // the ceiling's colour: none
		0x00, 0x00, 0x00, 0x00,        // its height, 0
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(SectorGlowWire, RoundTripsEveryColourAndHeight) {
	for (unsigned color : { 0u, 0x00ff8040u, 0xffffffffu })
		for (float height : { 0.f, 0.5f, 64.f, -1.f }) {
			const SentGlow sent = { 70000, color, height, ~color, height * 2 };
			Wire wire;
			WriteGlow(wire, sent);
			wire.openReader();
			ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
			ASSERT_EQ(SVC2_SETSECTORGLOW, wire.r.ReadByte());
			SentGlow got;
			ASSERT_TRUE(ReadGlow(wire.r, got));
			EXPECT_EQ(sent.sector, got.sector);
			EXPECT_EQ(sent.floorColor, got.floorColor);
			EXPECT_EQ(sent.ceilingColor, got.ceilingColor);
			EXPECT_EQ(0, std::memcmp(&sent.floorHeight, &got.floorHeight, sizeof(float)));
			EXPECT_EQ(0, std::memcmp(&sent.ceilingHeight, &got.ceilingHeight, sizeof(float)));
		}
}

TEST(SectorGlowWire, ATruncatedPacketIsRefused) {
	const SentGlow sent = { 3, 0x00ff0000u, 32.f, 0u, 0.f };
	Wire full;
	WriteGlow(full, sent);
	// [Doruk-Aksoy] Cut anywhere before the ceiling's height ends, the reader runs past the packet rather than inventing a glow.
	for (size_t cut = 2; cut < full.written(); cut++) {
		Wire wire;
		WriteGlow(wire, sent);
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		SentGlow got;
		EXPECT_FALSE(ReadGlow(wire.r, got)) << cut;
	}
}
