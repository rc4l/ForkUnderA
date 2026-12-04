// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUASETPLAYERFIELD, a player pawn's field a script wrote (features/acs-player-fields).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>
#include <string>

using zx::nettest::Wire;

namespace {

struct SentField { int netId; int field; int element; int value; std::string text; };

// [Doruk-Aksoy] What the generated FuaSetPlayerField::BuildNetCommand writes: an Actor is its net id as a short, a String its bytes and a NUL.
void WriteField(Wire &wire, const SentField &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASETPLAYERFIELD);
	wire.w.WriteShort(c.netId);
	wire.w.WriteShort(c.field);
	wire.w.WriteByte(c.element);
	wire.w.WriteLong(c.value);
	wire.w.WriteString(c.text.c_str());
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadField(BYTESTREAM_s &r, SentField &c) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.field = r.ReadShort();
	c.element = r.ReadByte();
	c.value = r.ReadLong();
	c.text = r.ReadString();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(PlayerFieldWire, IsAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before it keep their values, and it fits the SVC2 byte.
	EXPECT_EQ(105, SVC2_SETPLAYERPSPRITEDEH);
	EXPECT_EQ(106, SVC2_FUASETPLAYERFIELD);
	EXPECT_LT(SVC2_FUASETPLAYERFIELD, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(PlayerFieldWire, GoldenANumberAndAName) {
	Wire number;
	WriteField(number, { 0x0203, 24, 0, 96 * 0x10000, "" });
	const BYTE numberBytes[] = {
		232, 106,                      // SVC_EXTENDEDCOMMAND, SVC2_FUASETPLAYERFIELD
		0x03, 0x02,                    // the pawn's net id
		24, 0,                         // the field's place in the table
		0,                             // its element
		0x00, 0x00, 0x60, 0x00,        // 96.0 as ACS fixed point
		0,                             // no text
	};
	ASSERT_EQ(sizeof(numberBytes), number.written());
	EXPECT_EQ(0, std::memcmp(number.buf.data(), numberBytes, sizeof(numberBytes)));
	Wire name;
	WriteField(name, { 7, 69, 2, 0, "Imp" });
	const BYTE nameBytes[] = {
		232, 106,
		0x07, 0x00,
		69, 0,
		2,                             // the third effect actor
		0x00, 0x00, 0x00, 0x00,
		'I', 'm', 'p', 0,              // the class by name
	};
	ASSERT_EQ(sizeof(nameBytes), name.written());
	EXPECT_EQ(0, std::memcmp(name.buf.data(), nameBytes, sizeof(nameBytes)));
}

TEST(PlayerFieldWire, RoundTripsEveryShape) {
	const SentField cases[] = {
		{ 1, 0, 0, 0, "PLYC" },
		{ 0xffff, 69, 2, -1, "" },
		{ 300, 40, 0, int(0x80000000u), "" },
		{ 2, 21, 0, 0x7fffffff, "SomeVeryLongWeaponClassNameAMod_WouldUse" },
	};
	for (const SentField &sent : cases) {
		Wire wire;
		WriteField(wire, sent);
		wire.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
		ASSERT_EQ(SVC2_FUASETPLAYERFIELD, wire.r.ReadByte());
		SentField got;
		ASSERT_TRUE(ReadField(wire.r, got));
		EXPECT_EQ(sent.netId, got.netId);
		EXPECT_EQ(sent.field, got.field);
		EXPECT_EQ(sent.element, got.element);
		EXPECT_EQ(sent.value, got.value);
		EXPECT_EQ(sent.text, got.text);
	}
}

// [Doruk-Aksoy] A packet cut before the value reads past its end, which the parser reports.
TEST(PlayerFieldWire, APacketCutBeforeTheValueIsCaught) {
	Wire wire;
	WriteField(wire, { 9, 24, 0, 64 * 0x10000, "" });
	wire.openReader(8);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_FUASETPLAYERFIELD, wire.r.ReadByte());
	SentField got;
	EXPECT_FALSE(ReadField(wire.r, got));
}

// [Doruk-Aksoy] Text with no NUL in the packet stays in bounds; the client's ComputeWireOk refuses what a hostile field or element names.
TEST(PlayerFieldWire, UnterminatedTextStaysInBounds) {
	Wire wire;
	WriteField(wire, { 9, 21, 0, 0, "Pistol" });
	wire.openReader(wire.written() - 1);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_FUASETPLAYERFIELD, wire.r.ReadByte());
	SentField got;
	ReadField(wire.r, got);
	EXPECT_LE(got.text.size(), std::strlen("Pistol"));
	EXPECT_EQ(21, got.field);
}
