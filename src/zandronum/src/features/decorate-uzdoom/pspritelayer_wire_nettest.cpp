// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUASETPLAYERPSPRITELAYER, a jump on a player's overlay layer, features/decorate-uzdoom.
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <climits>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentLayer { int player; int classId; int offset; int layer; int fromOffset; };

// [Doruk-Aksoy] What the generated FuaSetPlayerPSpriteLayer::BuildNetCommand writes: a Player is its number as a byte, a Class its network index as a short.
void WriteLayer(Wire &wire, const SentLayer &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASETPLAYERPSPRITELAYER);
	wire.w.WriteByte(c.player);
	wire.w.WriteShort(c.classId);
	wire.w.WriteShort(c.offset);
	wire.w.WriteLong(c.layer);
	wire.w.WriteShort(c.fromOffset);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadLayer(BYTESTREAM_s &r, SentLayer &c) {
	c.player = r.ReadByte();
	c.classId = r.ReadShort();
	c.offset = r.ReadShort();
	c.layer = r.ReadLong();
	c.fromOffset = r.ReadShort();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(FuaPSpriteLayerWire, IsAppendedAfterTheLastExistingCommand) {
	EXPECT_EQ(110, SVC2_FUASOUNDACTORAT);
	EXPECT_EQ(111, SVC2_FUASETPLAYERPSPRITELAYER);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaPSpriteLayerWire, GoldenANegativeLayer) {
	Wire wire;
	WriteLayer(wire, { 3, 0x0102, 7, -2, 5 });
	const BYTE bytes[] = {
		232, 111,                      // SVC_EXTENDEDCOMMAND, SVC2_FUASETPLAYERPSPRITELAYER
		3,                             // the player
		0x02, 0x01,                    // the state owner's class index
		7, 0,                          // the state's offset in its owner
		0xFE, 0xFF, 0xFF, 0xFF,        // layer -2, below the weapon
		5, 0,                          // the state that jumped, in the same owner
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(FuaPSpriteLayerWire, RoundTripsEveryLayerAnOverlayCanTake) {
	for (int layer : { -INT_MAX, -1, 2, 999, 1001, INT_MAX - 3 }) {
		Wire wire;
		WriteLayer(wire, { 15, 400, 3000, layer, layer > 0 ? 2999 : -1 });
		wire.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
		ASSERT_EQ(SVC2_FUASETPLAYERPSPRITELAYER, wire.r.ReadByte());
		SentLayer got;
		ASSERT_TRUE(ReadLayer(wire.r, got));
		EXPECT_EQ(15, got.player);
		EXPECT_EQ(400, got.classId);
		EXPECT_EQ(3000, got.offset);
		EXPECT_EQ(layer, got.layer);
		EXPECT_EQ(layer > 0 ? 2999 : -1, got.fromOffset) << "-1 when the jumping state is not the target owner's";
	}
}

TEST(FuaPSpriteLayerWire, ALayerCutShortIsCaught) {
	Wire wire;
	WriteLayer(wire, { 1, 2, 3, 4, 5 });
	wire.openReader(11);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_FUASETPLAYERPSPRITELAYER, wire.r.ReadByte());
	SentLayer got;
	EXPECT_FALSE(ReadLayer(wire.r, got));
}
