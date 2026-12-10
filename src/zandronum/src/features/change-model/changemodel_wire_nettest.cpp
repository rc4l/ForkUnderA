// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUATHINGMODELDATA and SVC2_FUAPLAYERITEMMODELDATA, what A_ChangeModel and the model flag actions changed (features/change-model).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s, MAX_NETWORK_STRING
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>
#include <string>

using zx::nettest::Wire;

namespace {

// [Doruk-Aksoy] A spec as ComputeSpecText writes it: one slot drawing models/cube.obj.
const char kSpec[] = "ZXMDL1\nD\t\nF\t0\t0\t0\nS\t0\t-1\tm/\tc\t0\n";

// [Doruk-Aksoy] What the generated FuaThingModelData::BuildNetCommand writes: the actor's net id, then the text.
void WriteThing(Wire &wire, int netId, const char *data) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUATHINGMODELDATA);
	wire.w.WriteShort(netId);
	wire.w.WriteString(data);
}

// [Doruk-Aksoy] And FuaPlayerItemModelData's: a Player is its number as a byte, a Class its network index as a short.
void WriteItem(Wire &wire, int player, int classId, const char *data) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAPLAYERITEMMODELDATA);
	wire.w.WriteByte(player);
	wire.w.WriteShort(classId);
	wire.w.WriteString(data);
}

void SkipHeader(Wire &wire) {
	wire.r.ReadByte();
	wire.r.ReadByte();
}

} // namespace

TEST(FuaModelDataWire, AreAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before them keep their values, and they fit the SVC2 byte.
	EXPECT_EQ(SVC2_FUASECTORSKYBOX + 1, SVC2_FUATHINGMODELDATA);
	EXPECT_EQ(SVC2_FUATHINGMODELDATA + 1, SVC2_FUAPLAYERITEMMODELDATA);
	// [rc4l] Not the last, as features/zscript's interface event now follows them.
	EXPECT_LT(SVC2_FUAPLAYERITEMMODELDATA, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaModelDataWire, GoldenAnActorsSpec) {
	Wire wire;
	WriteThing(wire, 0x0102, kSpec);
	std::vector<BYTE> expected = { 232, static_cast<BYTE>(SVC2_FUATHINGMODELDATA), 0x02, 0x01 };
	expected.insert(expected.end(), kSpec, kSpec + sizeof(kSpec));
	EXPECT_EQ(expected, wire.bytes());
}

TEST(FuaModelDataWire, GoldenACarriedItemsSpecAndNoneAsEmpty) {
	Wire wire;
	WriteItem(wire, 3, 0x0405, "");
	const BYTE expected[] = { 232, static_cast<BYTE>(SVC2_FUAPLAYERITEMMODELDATA), 3, 0x05, 0x04, 0x00 };
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(FuaModelDataWire, RoundTripsTheTextWithItsTabsAndLineBreaks) {
	Wire wire;
	WriteItem(wire, 7, 300, kSpec);
	wire.openReader();
	SkipHeader(wire);
	EXPECT_EQ(7, wire.r.ReadByte());
	EXPECT_EQ(300, wire.r.ReadShort());
	EXPECT_EQ(std::string(kSpec), wire.r.ReadString());
	EXPECT_FALSE(wire.r.pbStream > wire.r.pbStreamEnd);
}

TEST(FuaModelDataWire, TextUnderTheStringLimitArrivesWholeAndLongerIsCut) {
	// [Doruk-Aksoy] Why the server sends nothing for a text of MAX_NETWORK_STRING or more: the client would read it cut.
	const std::string fits(MAX_NETWORK_STRING - 1, 'a'), cut(MAX_NETWORK_STRING, 'a');
	Wire wire(3 * MAX_NETWORK_STRING);
	WriteThing(wire, 1, fits.c_str());
	WriteThing(wire, 1, cut.c_str());
	wire.openReader();
	SkipHeader(wire);
	wire.r.ReadShort();
	EXPECT_EQ(fits, wire.r.ReadString());
	SkipHeader(wire);
	wire.r.ReadShort();
	EXPECT_EQ(fits, wire.r.ReadString());
	EXPECT_FALSE(wire.r.pbStream > wire.r.pbStreamEnd);
}

TEST(FuaModelDataWire, APacketCutInTheTextStaysInBounds) {
	Wire wire;
	WriteThing(wire, 9, kSpec);
	wire.openReader(10);
	SkipHeader(wire);
	EXPECT_EQ(9, wire.r.ReadShort());
	wire.r.ReadString();
	EXPECT_TRUE(wire.r.pbStream > wire.r.pbStreamEnd);
}
