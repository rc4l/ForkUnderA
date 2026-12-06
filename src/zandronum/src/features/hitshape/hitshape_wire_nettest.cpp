// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for the side count SVC2_SETTHINGSIZE carries for the debug hitbox overlay (features/hitshape), modelled on SERVERCOMMANDS_SetThingSize and the generator's field order in protocolspec/spec.things.txt.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

// [MGOOOOOO] network.h's ActorSizeFlag bits, which the command's flag Byte must hold.
constexpr int kRadius = 1, kHeight = 2, kHitRadius = 4, kHitHeight = 8, kHitSides = 16;

struct SizeCommand {
	unsigned short netid;
	int flags;
	int radius, height, hitradius, hitheight;
	int sides;
};

// [MGOOOOOO] What SERVERCOMMANDS_SetThingSize writes: the header, the net id, the flags, then each field its flag names, in order.
void WriteCommand(Wire &wire, const SizeCommand &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETTHINGSIZE);
	wire.w.WriteShort(c.netid);
	wire.w.WriteByte(c.flags);
	if (c.flags & kRadius) wire.w.WriteLong(c.radius);
	if (c.flags & kHeight) wire.w.WriteLong(c.height);
	if (c.flags & kHitRadius) wire.w.WriteLong(c.hitradius);
	if (c.flags & kHitHeight) wire.w.WriteLong(c.hitheight);
	if (c.flags & kHitSides) wire.w.WriteByte(c.sides);
}

// [MGOOOOOO] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadCommand(BYTESTREAM_s &r, SizeCommand &c) {
	c.netid = static_cast<unsigned short>(r.ReadShort());
	c.flags = r.ReadByte();
	if (c.flags & kRadius) c.radius = r.ReadLong();
	if (c.flags & kHeight) c.height = r.ReadLong();
	if (c.flags & kHitRadius) c.hitradius = r.ReadLong();
	if (c.flags & kHitHeight) c.hitheight = r.ReadLong();
	if (c.flags & kHitSides) c.sides = r.ReadByte();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(HitSidesWire, TheSideCountAloneIsOneByteAfterTheFlags) {
	Wire wire;
	WriteCommand(wire, SizeCommand{ 0x0123, kHitSides, 0, 0, 0, 0, 8 });
	const BYTE expected[] = {
		232, static_cast<BYTE>(SVC2_SETTHINGSIZE),   // SVC_EXTENDEDCOMMAND, SVC2_SETTHINGSIZE
		0x23, 0x01,                                  // the actor's net id
		16,                                          // ACTORSIZE_HITSIDES
		8,                                           // an octagon
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(HitSidesWire, TheSideCountComesAfterEveryOtherField) {
	Wire wire;
	WriteCommand(wire, SizeCommand{ 1, kRadius | kHeight | kHitRadius | kHitHeight | kHitSides, 16 << 16, 56 << 16, 64 << 16, 72 << 16, 32 });
	// [MGOOOOOO] Header 2, net id 2, flags 1, four Longs 16, then the side count last.
	ASSERT_EQ(22u, wire.written());
	EXPECT_EQ(32, wire.buf[21]);
}

TEST(HitSidesWire, ACommandWithoutTheBitIsUnchanged) {
	// [MGOOOOOO] Every sender that never sets the bit writes exactly what it wrote before the field existed.
	Wire wire;
	WriteCommand(wire, SizeCommand{ 1, kRadius | kHeight, 16 << 16, 56 << 16, 0, 0, 8 });
	EXPECT_EQ(13u, wire.written());
}

TEST(HitSidesWire, RoundTripsEveryCountWithAndWithoutTheOtherFields) {
	const int flagSets[] = { kHitSides, kHitRadius | kHitHeight | kHitSides, kRadius | kHeight | kHitRadius | kHitHeight | kHitSides };
	for (int flags : flagSets) {
		for (int sides = 4; sides <= 32; sides += 4) {
			Wire wire;
			WriteCommand(wire, SizeCommand{ 0xFFFF, flags, 20 << 16, 40 << 16, 60 << 16, 80 << 16, sides });
			wire.openReader();
			ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
			ASSERT_EQ(SVC2_SETTHINGSIZE, wire.r.ReadByte());
			SizeCommand got = { 0, 0, -1, -1, -1, -1, -1 };
			ASSERT_TRUE(ReadCommand(wire.r, got)) << flags << " " << sides;
			EXPECT_EQ(0xFFFF, got.netid);
			EXPECT_EQ(flags, got.flags);
			EXPECT_EQ(sides, got.sides);
			if (flags & kHitRadius) EXPECT_EQ(60 << 16, got.hitradius);
		}
	}
}

TEST(HitSidesWire, APacketCutBeforeTheSideCountIsNotExecuted) {
	Wire wire;
	WriteCommand(wire, SizeCommand{ 7, kHitRadius | kHitSides, 0, 0, 64 << 16, 0, 8 });
	// [MGOOOOOO] Header 2, net id 2, flags 1, the Long 4: the side count would be byte 10.
	wire.openReader(9);
	wire.r.ReadByte();
	wire.r.ReadByte();
	SizeCommand got = { 0, 0, 0, 0, 0, 0, 0 };
	EXPECT_FALSE(ReadCommand(wire.r, got));
	EXPECT_EQ(64 << 16, got.hitradius);
}
