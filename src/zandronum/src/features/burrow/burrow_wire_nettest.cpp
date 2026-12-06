// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for SVC2_FUATHINGBURROW, a missile's burrow as the server sends it (features/burrow).
// [MGOOOOOO] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/burrow/computation/burrow_compute.h"

#include <gtest/gtest.h>
#include <cstring>
#include <vector>

using zx::nettest::Wire;
using namespace zx::burrow;

namespace {

// [MGOOOOOO] What the generated FuaThingBurrow::BuildNetCommand writes: the header, the actor's net id, then the run field by field.
void WriteCommand(Wire &wire, int netId, const WireRun &r) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUATHINGBURROW);
	wire.w.WriteShort(netId);
	for (int v : { r.x, r.y, r.z, r.vx, r.vy, r.vz, r.gravity })
		wire.w.WriteLong(v);
	wire.w.WriteByte(r.outcome);
	wire.w.WriteByte(r.faces);
	wire.w.WriteByte(r.sides);
	for (int v : { r.uEntry, r.uIn, r.uOutStart, r.uOut, r.uExit, r.tIn, r.tOutStart, r.tOut, r.t })
		wire.w.WriteLong(v);
	wire.w.WriteByte(r.flags);
}

// [MGOOOOOO] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadCommand(BYTESTREAM_s &b, int &netId, WireRun &r) {
	netId = static_cast<unsigned short>(b.ReadShort());
	for (int *v : { &r.x, &r.y, &r.z, &r.vx, &r.vy, &r.vz, &r.gravity })
		*v = b.ReadLong();
	r.outcome = b.ReadByte();
	r.faces = b.ReadByte();
	r.sides = b.ReadByte();
	for (int *v : { &r.uEntry, &r.uIn, &r.uOutStart, &r.uOut, &r.uExit, &r.tIn, &r.tOutStart, &r.tOut, &r.t })
		*v = b.ReadLong();
	r.flags = b.ReadByte();
	return !(b.pbStream > b.pbStreamEnd);
}

// [MGOOOOOO] A drill 16 units short of a 64-thick wall at 10 a tic, 20 tics in and 3 out, as the server starts it.
BurrowRun Drill() {
	Flight f;
	f.x = 496;
	f.y = 128;
	f.z = 64;
	f.vx = 10;
	f.radius = 8;
	f.height = 8;
	Cell room, wall, far;
	room.floor.c = far.floor.c = 0;
	room.ceiling.c = far.ceiling.c = 256;
	wall.isVoid = true;
	wall.u0 = 1.6;
	wall.nx = far.nx = 1;
	far.u0 = 8.0;
	Request r;
	r.surfaces = SURF_Wall;
	return ComputeRunStart(f, ComputeBurrowPath(f, { room, wall, far }, 20, r), 20, 3);
}

} // namespace

TEST(BurrowWire, IsAppendedAfterTheLastExistingCommand) {
	// [MGOOOOOO] The ids shipped before it keep theirs, and the new one still fits the SVC2 byte.
	EXPECT_EQ(SVC2_FUASETPLAYERPSPRITELAYER + 1, SVC2_FUATHINGBURROW);
	EXPECT_EQ(SVC2_FUATHINGBURROW + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(BurrowWire, GoldenDrill) {
	const WireRun run = ComputeRunToWire(Drill());
	Wire wire;
	WriteCommand(wire, 0x0102, run);

	// [MGOOOOOO] 2 header bytes, the net id, seven longs, three bytes, nine longs and the flags byte: 72 bytes.
	ASSERT_EQ(72u, wire.written());
	const std::vector<BYTE> b = wire.bytes();
	EXPECT_EQ(SVC_EXTENDEDCOMMAND, b[0]);
	EXPECT_EQ(SVC2_FUATHINGBURROW, b[1]);
	const BYTE id[] = { 0x02, 0x01 };
	EXPECT_EQ(0, std::memcmp(&b[2], id, 2));
	// [MGOOOOOO] x 496.0 as raw 16.16 little-endian, then y 128.0.
	const BYTE xy[] = { 0x00, 0x00, 0xF0, 0x01, 0x00, 0x00, 0x80, 0x00 };
	EXPECT_EQ(0, std::memcmp(&b[4], xy, sizeof(xy)));
	// [MGOOOOOO] The tunnel outcome, both faces walls (1 | 1 << 4), both sides walls.
	EXPECT_EQ(OUT_Tunnel, b[32]);
	EXPECT_EQ(0x11, b[33]);
	EXPECT_EQ(0x00, b[34]);
	// [MGOOOOOO] tIn, 20 tics, as raw 16.16.
	const BYTE tIn[] = { 0x00, 0x00, 0x14, 0x00 };
	EXPECT_EQ(0, std::memcmp(&b[55], tIn, sizeof(tIn)));
	EXPECT_EQ(0, b[71]);
}

TEST(BurrowWire, RoundTripsTheRun) {
	const BurrowRun sent = Drill();
	Wire wire;
	WriteCommand(wire, 77, ComputeRunToWire(sent));
	wire.openReader();
	EXPECT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	EXPECT_EQ(SVC2_FUATHINGBURROW, wire.r.ReadByte());

	int netId = 0;
	WireRun got;
	ASSERT_TRUE(ReadCommand(wire.r, netId, got));
	EXPECT_EQ(77, netId);
	const BurrowRun back = ComputeRunFromWire(got, 8, 8);
	EXPECT_EQ(back.plan.outcome, sent.plan.outcome);
	EXPECT_NEAR(back.plan.uOut, sent.plan.uOut, 1.0 / 65536);
	EXPECT_NEAR(back.timeline.tOut, sent.timeline.tOut, 1.0 / 65536);
	EXPECT_EQ(ComputeRunTic(back).u, ComputeRunTic(ComputeRunFromWire(ComputeRunToWire(sent), 8, 8)).u);
	// [MGOOOOOO] Exactly consumed, so the next command in the packet starts in the right place.
	EXPECT_EQ(wire.r.pbStreamEnd, wire.r.pbStream);
}

TEST(BurrowWire, NegativeAndLargeValuesKeepTheirSign) {
	WireRun r;
	r.x = -2147483647 - 1;
	r.y = 2147483647;
	r.vz = -65536 * 12;
	r.t = 65536 * 300;
	r.flags = RUN_InBurrowState | RUN_DiesInside;
	Wire wire;
	WriteCommand(wire, 0xFFFF, r);
	wire.openReader();
	wire.r.ReadByte();
	wire.r.ReadByte();
	int netId = 0;
	WireRun got;
	ASSERT_TRUE(ReadCommand(wire.r, netId, got));
	EXPECT_EQ(0xFFFF, netId);
	EXPECT_EQ(r.x, got.x);
	EXPECT_EQ(r.y, got.y);
	EXPECT_EQ(r.vz, got.vz);
	EXPECT_EQ(r.t, got.t);
	EXPECT_EQ(r.flags, got.flags);
}

TEST(BurrowWire, EveryTruncationIsCaughtByTheParsersEndCheck) {
	// [MGOOOOOO] The generated parser drops the command when the cursor ends past pbStreamEnd; every cut must get there.
	const WireRun run = ComputeRunToWire(Drill());
	Wire full;
	WriteCommand(full, 5, run);
	const size_t size = full.written();
	for (size_t cut = 2; cut < size; ++cut) {
		Wire wire;
		WriteCommand(wire, 5, run);
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		int netId = 0;
		WireRun got;
		EXPECT_FALSE(ReadCommand(wire.r, netId, got)) << "cut at " << cut << " of " << size;
	}
}

TEST(BurrowWire, ThePropertiesRideSetThingProperty) {
	// [MGOOOOOO] SVC_SETTHINGPROPERTY carries the property in a Byte and its value in a Long: BurrowDistance 96.0 arrives as raw 16.16.
	for (int property : { kAPropBurrowDistance, kAPropBurrowEnterTime, kAPropBurrowExitTime, kAPropBurrowCount })
		EXPECT_LT(property, 256);
	Wire wire;
	wire.w.WriteByte(SVC_SETTHINGPROPERTY);
	wire.w.WriteShort(0x0123);
	wire.w.WriteByte(kAPropBurrowDistance);
	wire.w.WriteLong(96 * 65536);
	const BYTE expected[] = { SVC_SETTHINGPROPERTY, 0x23, 0x01, 57, 0x00, 0x00, 0x60, 0x00 };
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}
