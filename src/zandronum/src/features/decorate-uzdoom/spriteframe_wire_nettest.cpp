// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETTHINGSPRITEFRAME (A_CopySpriteFrame) and SVC_PLAYERDROPINVENTORY's amount (A_DropInventory), features/decorate-uzdoom.
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_*, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentSpriteFrame { int netId; int sprite; int frame; };
struct SentDrop { int player; int classId; int amount; };

// [Doruk-Aksoy] What the generated SetThingSpriteFrame::BuildNetCommand writes: an Actor is its net id as a short.
void WriteSpriteFrame(Wire &wire, const SentSpriteFrame &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETTHINGSPRITEFRAME);
	wire.w.WriteShort(c.netId);
	wire.w.WriteShort(c.sprite);
	wire.w.WriteByte(c.frame);
}

// [Doruk-Aksoy] What PlayerDropInventory::BuildNetCommand writes: the player, the item's class id as a short, then the amount.
void WriteDrop(Wire &wire, const SentDrop &c) {
	wire.w.WriteByte(SVC_PLAYERDROPINVENTORY);
	wire.w.WriteByte(c.player);
	wire.w.WriteShort(c.classId);
	wire.w.WriteLong(c.amount);
}

// [Doruk-Aksoy] What the generated parsers read after the header; false when they ran past the packet.
bool ReadSpriteFrame(BYTESTREAM_s &r, SentSpriteFrame &c) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.sprite = r.ReadShort();
	c.frame = r.ReadByte();
	return !(r.pbStream > r.pbStreamEnd);
}

bool ReadDrop(BYTESTREAM_s &r, SentDrop &c) {
	c.player = r.ReadByte();
	c.classId = r.ReadShort();
	c.amount = r.ReadLong();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(SpriteFrameWire, IsAppendedAfterTheLastExistingCommand) {
	EXPECT_EQ(105, SVC2_SETPLAYERPSPRITEDEH);
	EXPECT_EQ(106, SVC2_SETTHINGSPRITEFRAME);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(SpriteFrameWire, GoldenASpriteAndFrame) {
	Wire wire;
	WriteSpriteFrame(wire, { 0x0203, 0x0145, 7 });
	const BYTE bytes[] = {
		232, 106,                      // SVC_EXTENDEDCOMMAND, SVC2_SETTHINGSPRITEFRAME
		0x03, 0x02,                    // the thing's net id
		0x45, 0x01,                    // sprite 325
		7,                             // frame H
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(SpriteFrameWire, RoundTripsEverySpriteAndFrame) {
	for (int sprite : { 0, 1, 4095, 0x7fff }) {
		for (int frame : { 0, 25, 255 }) {
			Wire wire;
			WriteSpriteFrame(wire, { 0xffff, sprite, frame });
			wire.openReader();
			ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
			ASSERT_EQ(SVC2_SETTHINGSPRITEFRAME, wire.r.ReadByte());
			SentSpriteFrame got;
			ASSERT_TRUE(ReadSpriteFrame(wire.r, got));
			EXPECT_EQ(0xffff, got.netId);
			EXPECT_EQ(sprite, got.sprite);
			EXPECT_EQ(frame, got.frame);
		}
	}
}

TEST(SpriteFrameWire, ATruncatedSpriteFrameIsCaught) {
	Wire wire;
	WriteSpriteFrame(wire, { 9, 300, 2 });
	wire.openReader(5);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGSPRITEFRAME, wire.r.ReadByte());
	SentSpriteFrame got;
	EXPECT_FALSE(ReadSpriteFrame(wire.r, got));
}

TEST(DropAmountWire, GoldenADropOfForty) {
	Wire wire;
	WriteDrop(wire, { 2, 0x0110, 40 });
	const BYTE bytes[] = {
		static_cast<BYTE>(SVC_PLAYERDROPINVENTORY),
		2,                             // the player
		0x10, 0x01,                    // the item's class id
		40, 0, 0, 0,                   // the amount
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(DropAmountWire, RoundTripsTheDefaultAndLargeAmounts) {
	for (int amount : { -1, 1, 600, 0x7fffffff }) {
		Wire wire;
		WriteDrop(wire, { 63, 7, amount });
		wire.openReader();
		ASSERT_EQ(SVC_PLAYERDROPINVENTORY, wire.r.ReadByte());
		SentDrop got;
		ASSERT_TRUE(ReadDrop(wire.r, got));
		EXPECT_EQ(63, got.player);
		EXPECT_EQ(7, got.classId);
		EXPECT_EQ(amount, got.amount);
	}
}

TEST(DropAmountWire, ADropCutInsideItsAmountIsCaught) {
	Wire wire;
	WriteDrop(wire, { 1, 7, 5 });
	wire.openReader(6);
	ASSERT_EQ(SVC_PLAYERDROPINVENTORY, wire.r.ReadByte());
	SentDrop got;
	EXPECT_FALSE(ReadDrop(wire.r, got));
}
