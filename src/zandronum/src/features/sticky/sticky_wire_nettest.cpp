// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for SVC2_FUATHINGSTICK, an actor's stick or release as the server sends it (features/sticky).
// [MGOOOOOO] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/sticky/computation/sticky_compute.h"

#include <gtest/gtest.h>
#include <cstring>
#include <vector>

using zx::nettest::Wire;
using namespace zx::sticky;

namespace {

// [MGOOOOOO] What the generated FuaThingStick::BuildNetCommand writes: the header, the actor's net id, three bytes, then seven longs.
void WriteCommand(Wire &wire, int netId, const WireStick &s) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUATHINGSTICK);
	wire.w.WriteShort(netId);
	wire.w.WriteByte(s.anchor);
	wire.w.WriteByte(s.stuckTo);
	wire.w.WriteByte(s.flags);
	for (int v : { s.ref, s.line, s.ox, s.oy, s.oz, static_cast<int>(s.angle), s.tics })
		wire.w.WriteLong(v);
}

// [MGOOOOOO] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadCommand(BYTESTREAM_s &b, int &netId, WireStick &s) {
	netId = static_cast<unsigned short>(b.ReadShort());
	s.anchor = b.ReadByte();
	s.stuckTo = b.ReadByte();
	s.flags = b.ReadByte();
	int angle = 0;
	for (int *v : { &s.ref, &s.line, &s.ox, &s.oy, &s.oz, &angle, &s.tics })
		*v = b.ReadLong();
	s.angle = static_cast<uint32_t>(angle);
	return !(b.pbStream > b.pbStreamEnd);
}

// [MGOOOOOO] A drill stuck to the actor with net id 0x0203, 20 behind and 8 up of it, turning with it, 40 tics in.
WireStick OnActor() {
	WireStick s;
	s.anchor = ANCHOR_Actor;
	s.stuckTo = STUCK_Actor;
	s.flags = STICK_Turns;
	s.ref = 0x0203;
	s.ox = ComputeToWire16(-20LL * 65536);
	s.oz = ComputeToWire16(8LL * 65536);
	s.angle = 0x80000000u;
	s.tics = 40;
	return s;
}

} // namespace

TEST(StickyWire, IsAppendedAfterTheLastExistingCommand) {
	// [MGOOOOOO] The ids shipped before it keep theirs, and the new one still fits the SVC2 byte.
	EXPECT_EQ(SVC2_FUATHINGBURROW + 1, SVC2_FUATHINGSTICK);
	EXPECT_EQ(SVC2_FUATHINGSTICK + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(StickyWire, GoldenStickToAnActor) {
	Wire wire;
	WriteCommand(wire, 0x0102, OnActor());

	// [MGOOOOOO] 2 header bytes, the net id, three bytes and seven longs: 35 bytes.
	ASSERT_EQ(35u, wire.written());
	const std::vector<BYTE> b = wire.bytes();
	const BYTE head[] = { SVC_EXTENDEDCOMMAND, SVC2_FUATHINGSTICK, 0x02, 0x01, ANCHOR_Actor, STUCK_Actor, STICK_Turns };
	EXPECT_EQ(0, std::memcmp(&b[0], head, sizeof(head)));
	// [MGOOOOOO] The host's net id, then no line, little-endian.
	const BYTE refLine[] = { 0x03, 0x02, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF };
	EXPECT_EQ(0, std::memcmp(&b[7], refLine, sizeof(refLine)));
	// [MGOOOOOO] x -20.0 as raw 16.16, y 0, z 8.0.
	const BYTE offset[] = { 0x00, 0x00, 0xEC, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00 };
	EXPECT_EQ(0, std::memcmp(&b[15], offset, sizeof(offset)));
	// [MGOOOOOO] The kept angle, half a turn, and 40 tics.
	const BYTE tail[] = { 0x00, 0x00, 0x00, 0x80, 0x28, 0x00, 0x00, 0x00 };
	EXPECT_EQ(0, std::memcmp(&b[27], tail, sizeof(tail)));
}

TEST(StickyWire, RoundTripsAStickAndARelease) {
	for (const WireStick &sent : { OnActor(), WireStick() }) {
		Wire wire;
		WriteCommand(wire, 77, sent);
		wire.openReader();
		EXPECT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
		EXPECT_EQ(SVC2_FUATHINGSTICK, wire.r.ReadByte());
		int netId = 0;
		WireStick got;
		got.line = 5;
		ASSERT_TRUE(ReadCommand(wire.r, netId, got));
		EXPECT_EQ(77, netId);
		EXPECT_EQ(sent.anchor, got.anchor);
		EXPECT_EQ(sent.stuckTo, got.stuckTo);
		EXPECT_EQ(sent.flags, got.flags);
		EXPECT_EQ(sent.ref, got.ref);
		EXPECT_EQ(sent.line, got.line);
		EXPECT_EQ(sent.ox, got.ox);
		EXPECT_EQ(sent.oy, got.oy);
		EXPECT_EQ(sent.oz, got.oz);
		EXPECT_EQ(sent.angle, got.angle);
		EXPECT_EQ(sent.tics, got.tics);
		EXPECT_TRUE(ComputeWireValid(got));
		// [MGOOOOOO] Exactly consumed, so the next command in the packet starts in the right place.
		EXPECT_EQ(wire.r.pbStreamEnd, wire.r.pbStream);
	}
}

TEST(StickyWire, FarOffsetsAndAWholeTurnKeepTheirBits) {
	WireStick s;
	s.anchor = ANCHOR_Static;
	s.stuckTo = STUCK_Wall;
	s.line = 70000;
	s.ox = ComputeToWire16(-((int64_t)40000 << 16));
	s.oy = ComputeToWire16((int64_t)32767 << 16);
	s.angle = 0xFFFFFFFFu;
	Wire wire;
	WriteCommand(wire, 0xFFFF, s);
	wire.openReader();
	wire.r.ReadByte();
	wire.r.ReadByte();
	int netId = 0;
	WireStick got;
	ASSERT_TRUE(ReadCommand(wire.r, netId, got));
	EXPECT_EQ(0xFFFF, netId);
	EXPECT_EQ(70000, got.line);
	// [MGOOOOOO] Past what 16.16 carries a coordinate is held to the long's least, as every legacy position is.
	EXPECT_EQ(INT32_MIN, got.ox);
	EXPECT_EQ(32767 * 65536, got.oy);
	EXPECT_EQ(0xFFFFFFFFu, got.angle);
}

TEST(StickyWire, EveryTruncationIsCaughtByTheParsersEndCheck) {
	// [MGOOOOOO] The generated parser drops the command when the cursor ends past pbStreamEnd; every cut must get there.
	Wire full;
	WriteCommand(full, 5, OnActor());
	const size_t size = full.written();
	for (size_t cut = 2; cut < size; ++cut) {
		Wire wire;
		WriteCommand(wire, 5, OnActor());
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		int netId = 0;
		WireStick got;
		EXPECT_FALSE(ReadCommand(wire.r, netId, got)) << "cut at " << cut << " of " << size;
	}
}

TEST(StickyWire, AClientRefusesWhatNoServerSends) {
	// [MGOOOOOO] A damaged command's anchor, what it struck or a machine's own flag leaves the client's copy as it was.
	Wire wire;
	WireStick bad = OnActor();
	bad.flags |= STICK_Held;
	WriteCommand(wire, 9, bad);
	wire.openReader();
	wire.r.ReadByte();
	wire.r.ReadByte();
	int netId = 0;
	WireStick got;
	ASSERT_TRUE(ReadCommand(wire.r, netId, got));
	EXPECT_FALSE(ComputeWireValid(got));
}
