// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// [Kaori-Chani] Wire tests for the drawn tics in a move command (WriteDrawnTold, ReadDrawnTold):
// the byte for every player, the tics drawn ahead, a count, and a player number and byte for each
// told apart, over the engine's own BYTESTREAM_s, with a hostile client's entries and a packet cut
// off.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "features/net-snapshot/computation/drawntic_compute.h"

#include <gtest/gtest.h>
#include <vector>

using namespace zx::netsnapshot;
using zx::nettest::Wire;

// [Kaori-Chani] What follows the tics in a command, to show the stream is still in its place.
static const int kAfter = 0x5A;

static Wire dw_Raw(const std::vector<int>& bytes)
{
	Wire wire;
	for (size_t k = 0; k < bytes.size(); ++k)
		wire.w.WriteByte(bytes[k]);
	wire.w.WriteByte(kAfter);
	wire.openReader();
	return wire;
}

TEST(DrawnTicWire, NoneToldApartCostsThreeBytes)
{
	Wire wire;
	SnapDrawnTold t = SnapDrawnTold();
	t.all = 17;
	t.frame = 5;
	WriteDrawnTold(wire.w, t);
	EXPECT_EQ((std::vector<BYTE>{ 17, 5, 0 }), wire.bytes());
}

TEST(DrawnTicWire, EachToldApartTakesTwoAndComesBack)
{
	Wire wire;
	SnapDrawnTold t = SnapDrawnTold();
	t.all = 17;
	t.frame = 32;
	t.own[2] = 65;
	t.own[63] = 255;
	WriteDrawnTold(wire.w, t);
	wire.w.WriteByte(kAfter);
	EXPECT_EQ((std::vector<BYTE>{ 17, 32, 2, 2, 65, 63, 255, kAfter }), wire.bytes());
	wire.openReader();
	const SnapDrawnTold got = ReadDrawnTold(wire.r, 0);
	EXPECT_EQ(17, got.all);
	EXPECT_EQ(32, got.frame);
	for (int p = 0; p < SNAP_DRAWN_PLAYERS; ++p)
		EXPECT_EQ(t.own[p], got.own[p]) << p;
	EXPECT_EQ(kAfter, wire.r.ReadByte());
}

TEST(DrawnTicWire, TicsDrawnAheadTakeTwoBytesMoreAndOnesOwnTicsNone)
{
	Wire wire;
	SnapDrawnTold t = SnapDrawnTold();
	t.all = 17;
	t.frame = 32;
	t.ahead = 0x8005;
	t.own[1] = 40;
	t.own[63] = 41;
	t.bOwnTics[63] = true;
	WriteDrawnTold(wire.w, t);
	wire.w.WriteByte(kAfter);
	EXPECT_EQ((std::vector<BYTE>{ 17, 0xA0, 0x05, 0x80, 2, 1, 40, 0xBF, 41, kAfter }),
		wire.bytes());
	wire.openReader();
	const SnapDrawnTold got = ReadDrawnTold(wire.r, 0);
	EXPECT_EQ(32, got.frame);
	EXPECT_EQ(0x8005, got.ahead);
	EXPECT_EQ(40, got.own[1]);
	EXPECT_FALSE(got.bOwnTics[1]);
	EXPECT_EQ(41, got.own[63]);
	EXPECT_TRUE(got.bOwnTics[63]);
	EXPECT_EQ(kAfter, wire.r.ReadByte());
	for (size_t cut = 0; cut < 4; ++cut)
	{
		wire.openReader(cut);
		EXPECT_EQ(0, ReadDrawnTold(wire.r, 0).ahead) << cut;
	}
}

TEST(DrawnTicWire, EveryPlayerToldApartFits)
{
	Wire wire;
	SnapDrawnTold t = SnapDrawnTold();
	t.all = 1;
	for (int p = 1; p < SNAP_DRAWN_PLAYERS; ++p)
		t.own[p] = (BYTE)(p + 1);
	WriteDrawnTold(wire.w, t);
	EXPECT_EQ(3u + 2u * 63u, wire.written());
	wire.openReader();
	EXPECT_EQ(63u, ComputeDrawnOwn(ReadDrawnTold(wire.r, 0)));
}

TEST(DrawnTicWire, ABadEntryIsLeftOutAndTheRestStayInPlace)
{
	// [Kaori-Chani] From player 3: their own, one past the last player, a good one, it again, one
	// that tells nothing, and another good one.
	Wire wire = dw_Raw({ 17, 33, 6, 3, 40, 64, 41, 5, 42, 5, 43, 6, 0, 7, 44 });
	const SnapDrawnTold got = ReadDrawnTold(wire.r, 3);
	EXPECT_EQ(17, got.all);
	EXPECT_EQ(SNAP_OWN_MOST, got.frame) << "held to two tics";
	EXPECT_EQ(2u, ComputeDrawnOwn(got));
	EXPECT_EQ(42, got.own[5]);
	EXPECT_EQ(44, got.own[7]);
	EXPECT_EQ(kAfter, wire.r.ReadByte());
}

TEST(DrawnTicWire, TheMostACountSaysIsReadThrough)
{
	std::vector<int> bytes = { 17, 0, 255 };
	for (int k = 0; k < 255; ++k)
	{
		bytes.push_back(k);
		bytes.push_back(9);
	}
	Wire wire = dw_Raw(bytes);
	EXPECT_EQ(63u, ComputeDrawnOwn(ReadDrawnTold(wire.r, 0)));
	EXPECT_EQ(kAfter, wire.r.ReadByte());
}

TEST(DrawnTicWire, APacketCutOffKeepsOnlyWhatItHeld)
{
	Wire wire;
	SnapDrawnTold t = SnapDrawnTold();
	t.all = 17;
	t.frame = 9;
	t.own[2] = 65;
	t.own[4] = 66;
	WriteDrawnTold(wire.w, t);
	const struct { int all; unsigned int own; } want[] = { { 0, 0 }, { 17, 0 }, { 17, 0 },
		{ 17, 0 }, { 17, 0 }, { 17, 1 }, { 17, 1 }, { 17, 2 } };
	for (size_t cut = 0; cut <= wire.written(); ++cut)
	{
		wire.openReader(cut);
		const SnapDrawnTold got = ReadDrawnTold(wire.r, 0);
		EXPECT_EQ(want[cut].all, got.all) << cut;
		EXPECT_EQ(want[cut].own, ComputeDrawnOwn(got)) << cut;
		EXPECT_EQ((cut >= 2) ? 9 : 0, got.frame) << cut;
		EXPECT_EQ((cut >= 5) ? 65 : 0, got.own[2]) << cut;
	}
}
