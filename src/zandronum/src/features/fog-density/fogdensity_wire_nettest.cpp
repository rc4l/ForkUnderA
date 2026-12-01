// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETSECTORFOGDENSITY, a sector's own fog density (features/fog-density).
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

struct SentDensity { int sector; int density; };

void WriteDensity(Wire &wire, const SentDensity &d) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETSECTORFOGDENSITY);
	wire.w.WriteLong(d.sector);
	wire.w.WriteShort(d.density);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadDensity(BYTESTREAM_s &r, SentDensity &d) {
	d.sector = r.ReadLong();
	d.density = r.ReadShort();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(FogDensityWire, IsAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before it keep their values, and it fits the SVC2 byte.
	EXPECT_EQ(99, SVC2_SETSECTORGLOW);
	EXPECT_EQ(100, SVC2_SETSECTORFOGDENSITY);
	EXPECT_EQ(SVC2_SETSECTORFOGDENSITY + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FogDensityWire, GoldenAMapsHighestDensity) {
	Wire wire;
	WriteDensity(wire, { 0x0102, 256 });
	const BYTE expected[] = {
		232, 100,                      // SVC_EXTENDEDCOMMAND, SVC2_SETSECTORFOGDENSITY
		0x02, 0x01, 0x00, 0x00,        // the sector
		0x00, 0x01,                    // the density, 256, past a byte
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(FogDensityWire, RoundTripsEveryDensity) {
	for (int density : { 0, 1, 64, 255, 256 }) {
		const SentDensity sent = { 70000, density };
		Wire wire;
		WriteDensity(wire, sent);
		wire.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
		ASSERT_EQ(SVC2_SETSECTORFOGDENSITY, wire.r.ReadByte());
		SentDensity got;
		ASSERT_TRUE(ReadDensity(wire.r, got));
		EXPECT_EQ(sent.sector, got.sector);
		EXPECT_EQ(sent.density, got.density);
	}
}

TEST(FogDensityWire, ATruncatedPacketIsRefused) {
	const SentDensity sent = { 3, 128 };
	Wire full;
	WriteDensity(full, sent);
	// [Doruk-Aksoy] Cut anywhere before the density ends, the reader runs past the packet rather than inventing one.
	for (size_t cut = 2; cut < full.written(); cut++) {
		Wire wire;
		WriteDensity(wire, sent);
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		SentDensity got;
		EXPECT_FALSE(ReadDensity(wire.r, got)) << cut;
	}
}
