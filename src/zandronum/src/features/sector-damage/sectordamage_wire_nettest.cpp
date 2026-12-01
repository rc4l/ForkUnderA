// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETSECTORDAMAGE, a sector's own damage fields a client's damage tint reads (features/sector-damage).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>
#include <string>

using zx::nettest::Wire;

namespace {

// [Doruk-Aksoy] The fields in the spec's order; the type a predefined name's index as a short, or -1 and its text.
struct SentDamage { int sector, amount, typeIndex; std::string typeText; int interval, leak, flags; };

void WriteDamage(Wire &wire, const SentDamage &d) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETSECTORDAMAGE);
	wire.w.WriteLong(d.sector);
	wire.w.WriteLong(d.amount);
	wire.w.WriteShort(d.typeIndex);
	if (d.typeIndex == -1) wire.w.WriteString(d.typeText.c_str());
	wire.w.WriteShort(d.interval);
	wire.w.WriteShort(d.leak);
	wire.w.WriteShort(d.flags);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadDamage(BYTESTREAM_s &r, SentDamage &d) {
	d.sector = r.ReadLong();
	d.amount = r.ReadLong();
	d.typeIndex = static_cast<short>(r.ReadShort());
	d.typeText = d.typeIndex == -1 ? r.ReadString() : "";
	d.interval = static_cast<short>(r.ReadShort());
	d.leak = static_cast<short>(r.ReadShort());
	d.flags = static_cast<short>(r.ReadShort());
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(SectorDamageWire, IsAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before it keep their values, and it fits the SVC2 byte.
	EXPECT_EQ(97, SVC2_SETLINEMAPPED);
	EXPECT_EQ(98, SVC2_SETSECTORDAMAGE);
	EXPECT_EQ(SVC2_SETSECTORDAMAGE + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(SectorDamageWire, GoldenANamedTypeThatHurtsMonsters) {
	Wire wire;
	WriteDamage(wire, { 0x0102, 20, -1, "ZxAcid", 16, 5, 0x80 });
	const BYTE expected[] = {
		232, 98,                       // SVC_EXTENDEDCOMMAND, SVC2_SETSECTORDAMAGE
		0x02, 0x01, 0x00, 0x00,        // the sector
		20, 0, 0, 0,                   // the amount
		0xFF, 0xFF,                    // the type: no predefined name...
		'Z', 'x', 'A', 'c', 'i', 'd', 0,   // ...its text
		16, 0,                         // the interval
		5, 0,                          // the leak
		0x80, 0,                       // the flags: hurt monsters
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(SectorDamageWire, RoundTripsHealsAndEveryLeak) {
	for (int amount : { 0, 1, -1, -25, 1000000 })
		for (int leak : { 0, 5, 256 })
			for (int typeIndex : { 0, 1234, -1 }) {
				const SentDamage sent = { 70000, amount, typeIndex, typeIndex == -1 ? "Slime2" : "", 32, leak, 0x3FF };
				Wire wire;
				WriteDamage(wire, sent);
				wire.openReader();
				ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
				ASSERT_EQ(SVC2_SETSECTORDAMAGE, wire.r.ReadByte());
				SentDamage got;
				ASSERT_TRUE(ReadDamage(wire.r, got));
				EXPECT_EQ(sent.sector, got.sector);
				EXPECT_EQ(sent.amount, got.amount);
				EXPECT_EQ(sent.typeIndex, got.typeIndex);
				EXPECT_EQ(sent.typeText, got.typeText);
				EXPECT_EQ(sent.interval, got.interval);
				EXPECT_EQ(sent.leak, got.leak);
				EXPECT_EQ(sent.flags, got.flags);
			}
}

TEST(SectorDamageWire, ATruncatedPacketIsRefused) {
	const SentDamage sent = { 3, 10, -1, "ZxAcid", 32, 0, 0 };
	Wire full;
	WriteDamage(full, sent);
	// [Doruk-Aksoy] Cut anywhere before the flags end, the reader runs past the packet rather than inventing a field.
	for (size_t cut = 2; cut < full.written(); cut++) {
		Wire wire;
		WriteDamage(wire, sent);
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		SentDamage got;
		EXPECT_FALSE(ReadDamage(wire.r, got)) << cut;
	}
}
