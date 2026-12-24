// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

// [Kaori-Chani] Wire tests for SVC2_FUAPLAYERWEAPONJUMP, a jump of a player's weapon or flash, its
// fields in the generator's order (protocolspec/spec.misc.txt), whose dispatcher can't be linked.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentJump { int player, weapon, from, to, position, number; };

void WriteJump(Wire &wire, const SentJump &j)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAPLAYERWEAPONJUMP);
	wire.w.WriteByte(j.player);
	wire.w.WriteShort(j.weapon);
	wire.w.WriteShort(j.from);
	wire.w.WriteShort(j.to);
	wire.w.WriteByte(j.position);
	wire.w.WriteByte(j.number);
}

// [Kaori-Chani] As the generated parser reads it, false when it ran past the packet.
bool ReadJump(BYTESTREAM_s &r, SentJump &j)
{
	j.player = r.ReadByte();
	j.weapon = r.ReadShort();
	j.from = r.ReadShort();
	j.to = r.ReadShort();
	j.position = r.ReadByte();
	j.number = r.ReadByte();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(FuaWeaponJumpWire, IsAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(119, SVC2_FUASETVIEWFOG);
	EXPECT_EQ(120, SVC2_FUAPLAYERWEAPONJUMP);
	EXPECT_EQ(SVC2_FUAPLAYERWEAPONJUMP + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaWeaponJumpWire, GoldenAFlashJump)
{
	Wire wire;
	WriteJump(wire, { 3, 0x0102, 0x0405, 0x0607, 1, 200 });
	const BYTE bytes[] = {
		232, 120,	// SVC_EXTENDEDCOMMAND, SVC2_FUAPLAYERWEAPONJUMP
		3,			// the player
		0x02, 0x01,	// the weapon's class index
		0x05, 0x04,	// the state that jumped, as a record names it
		0x07, 0x06,	// and the one it went to
		1,			// the flash
		200,		// the jump's number
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

// [Kaori-Chani] A record's state is a whole word, which a signed short brings back once cast.
TEST(FuaWeaponJumpWire, RoundTripsEveryWordAStateCanTake)
{
	for (int state : { 0, 1, 0x7FFF, 0x8000, 0xFFFE })
	{
		Wire wire;
		WriteJump(wire, { 15, 400, state, state ^ 1, 0, 255 });
		wire.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
		ASSERT_EQ(SVC2_FUAPLAYERWEAPONJUMP, wire.r.ReadByte());
		SentJump got;
		ASSERT_TRUE(ReadJump(wire.r, got));
		EXPECT_EQ(15, got.player);
		EXPECT_EQ(400, got.weapon);
		EXPECT_EQ(state, (int)(WORD)got.from);
		EXPECT_EQ(state ^ 1, (int)(WORD)got.to);
		EXPECT_EQ(0, got.position);
		EXPECT_EQ(255, got.number);
	}
}

TEST(FuaWeaponJumpWire, AJumpCutShortIsCaught)
{
	Wire wire;
	WriteJump(wire, { 1, 2, 3, 4, 0, 6 });
	wire.openReader(wire.written() - 1);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_FUAPLAYERWEAPONJUMP, wire.r.ReadByte());
	SentJump got;
	EXPECT_FALSE(ReadJump(wire.r, got));
}
