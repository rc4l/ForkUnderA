// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETTHINGFRAMEDEH and SVC2_SETPLAYERPSPRITEDEH, a thing's and a player layer's frame by DeHackEd number (features/mbf21).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentThingFrame { int netId; int frame; bool callStateFunction; };
struct SentPlayerFrame { int player; int frame; int position; };

// [Doruk-Aksoy] What the generated SetThingFrameDeh::BuildNetCommand writes: an Actor is its net id as a short, a Bool a bit.
void WriteThingFrame(Wire &wire, const SentThingFrame &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETTHINGFRAMEDEH);
	wire.w.WriteShort(c.netId);
	wire.w.WriteLong(c.frame);
	wire.w.WriteBit(c.callStateFunction);
}

void WritePlayerFrame(Wire &wire, const SentPlayerFrame &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETPLAYERPSPRITEDEH);
	wire.w.WriteByte(c.player);
	wire.w.WriteLong(c.frame);
	wire.w.WriteByte(c.position);
}

// [Doruk-Aksoy] What the generated parsers read after the two header bytes; false when they ran past the packet.
bool ReadThingFrame(BYTESTREAM_s &r, SentThingFrame &c) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.frame = r.ReadLong();
	c.callStateFunction = r.ReadBit();
	return !(r.pbStream > r.pbStreamEnd);
}

bool ReadPlayerFrame(BYTESTREAM_s &r, SentPlayerFrame &c) {
	c.player = r.ReadByte();
	c.frame = r.ReadLong();
	c.position = r.ReadByte();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(Mbf21FrameWire, AreAppendedAfterTheLastExistingCommands) {
	// [Doruk-Aksoy] The ids shipped before them keep their values, and they fit the SVC2 byte.
	EXPECT_EQ(102, SVC2_SETLINEHEALTH);
	EXPECT_EQ(103, SVC2_FUASOUNDVOLUME);
	EXPECT_EQ(104, SVC2_SETTHINGFRAMEDEH);
	EXPECT_EQ(105, SVC2_SETPLAYERPSPRITEDEH);
	EXPECT_LT(SVC2_SETPLAYERPSPRITEDEH, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(Mbf21FrameWire, GoldenAThingsAndAPlayersFrame) {
	Wire thing;
	WriteThingFrame(thing, { 0x0203, 20001, true });
	const BYTE thingBytes[] = {
		232, 104,                      // SVC_EXTENDEDCOMMAND, SVC2_SETTHINGFRAMEDEH
		0x03, 0x02,                    // the thing's net id
		0x21, 0x4e, 0x00, 0x00,        // DeHackEd frame 20001, past a short's reach of frames
		0x01,                          // the bit byte: call the state's function
	};
	ASSERT_EQ(sizeof(thingBytes), thing.written());
	EXPECT_EQ(0, std::memcmp(thing.buf.data(), thingBytes, sizeof(thingBytes)));
	Wire player;
	WritePlayerFrame(player, { 3, 20011, 1 });
	const BYTE playerBytes[] = {
		232, 105,                      // SVC_EXTENDEDCOMMAND, SVC2_SETPLAYERPSPRITEDEH
		3,                             // the player
		0x2b, 0x4e, 0x00, 0x00,        // DeHackEd frame 20011
		1,                             // the flash layer
	};
	ASSERT_EQ(sizeof(playerBytes), player.written());
	EXPECT_EQ(0, std::memcmp(player.buf.data(), playerBytes, sizeof(playerBytes)));
}

TEST(Mbf21FrameWire, RoundTripEveryFrame) {
	for (int frame : { 1, 15999, 16000, 70000, 0x7fffffff }) {
		Wire thing;
		WriteThingFrame(thing, { 0xffff, frame, false });
		thing.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, thing.r.ReadByte());
		ASSERT_EQ(SVC2_SETTHINGFRAMEDEH, thing.r.ReadByte());
		SentThingFrame gotThing;
		ASSERT_TRUE(ReadThingFrame(thing.r, gotThing));
		EXPECT_EQ(0xffff, gotThing.netId);
		EXPECT_EQ(frame, gotThing.frame);
		EXPECT_FALSE(gotThing.callStateFunction);
		Wire player;
		WritePlayerFrame(player, { 63, frame, 0 });
		player.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, player.r.ReadByte());
		ASSERT_EQ(SVC2_SETPLAYERPSPRITEDEH, player.r.ReadByte());
		SentPlayerFrame gotPlayer;
		ASSERT_TRUE(ReadPlayerFrame(player.r, gotPlayer));
		EXPECT_EQ(63, gotPlayer.player);
		EXPECT_EQ(frame, gotPlayer.frame);
		EXPECT_EQ(0, gotPlayer.position);
	}
}

// [Doruk-Aksoy] A packet cut inside the frame reads past its end, which the parser reports.
TEST(Mbf21FrameWire, ATruncatedFrameIsCaught) {
	Wire thing;
	WriteThingFrame(thing, { 9, 20000, true });
	thing.openReader(4);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, thing.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGFRAMEDEH, thing.r.ReadByte());
	SentThingFrame got;
	EXPECT_FALSE(ReadThingFrame(thing.r, got));
}
