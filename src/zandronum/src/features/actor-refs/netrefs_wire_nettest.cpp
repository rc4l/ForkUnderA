// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUAACSSCRIPTEXECUTEREFS (fua_NamedExecuteRefs) and SVC2_FUAPLAYERBODY, written in the generator's field order (protocolspec/spec.misc.txt) since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/actor-refs/computation/netrefs_compute.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>

using zx::nettest::Wire;
using namespace zx::actorrefs;

namespace {

struct SentRefs { int netid; int activator; int lineid; int levelnum; int refmask; int args[4]; bool backSide; bool always; };

// [Doruk-Aksoy] What the generated FuaACSScriptExecuteRefs::BuildNetCommand writes, header first.
void WriteRefs(Wire &wire, const SentRefs &c)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAACSSCRIPTEXECUTEREFS);
	wire.w.WriteShort(c.netid);
	wire.w.WriteShort(c.activator);
	wire.w.WriteLong(c.lineid);
	wire.w.WriteByte(c.levelnum);
	wire.w.WriteByte(c.refmask);
	for (int a : c.args)
		wire.w.WriteVariable(a);
	wire.w.WriteBit(c.backSide);
	wire.w.WriteBit(c.always);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadRefs(BYTESTREAM_s &r, SentRefs &c)
{
	c.netid = r.ReadShort();
	c.activator = static_cast<unsigned short>(r.ReadShort());
	c.lineid = r.ReadLong();
	c.levelnum = r.ReadByte();
	c.refmask = r.ReadByte();
	for (int &a : c.args)
		a = r.ReadVariable();
	c.backSide = r.ReadBit();
	c.always = r.ReadBit();
	return !(r.pbStream > r.pbStreamEnd);
}

void SkipHeader(Wire &wire)
{
	wire.r.ReadByte();
	wire.r.ReadByte();
}

// [Doruk-Aksoy] Script 258 by player 4's body, args 0 and 2 refs: a monster's net ref, then 7, then a ref this client does not hold, then a plain -3.
SentRefs Sample()
{
	return { 0x0102, 5, -1, 0, 0x5, { ComputeNetRefValue(70, 2), 7, 0, -3 }, false, true };
}

} // namespace

TEST(NetRefsWire, AreAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(119, SVC2_FUASETVIEWFOG);
	EXPECT_EQ(120, SVC2_FUAACSSCRIPTEXECUTEREFS);
	EXPECT_EQ(121, SVC2_FUAPLAYERBODY);
	EXPECT_EQ(SVC2_FUAPLAYERBODY + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(NetRefsWire, GoldenAMonsterRefAndOneNotHeld)
{
	Wire wire;
	WriteRefs(wire, Sample());
	const BYTE expected[] = {
		232, 120,                  // SVC_EXTENDEDCOMMAND, SVC2_FUAACSSCRIPTEXECUTEREFS
		0x02, 0x01,                // the script's net id
		0x05, 0x00,                // the activator's net id
		0xFF, 0xFF, 0xFF, 0xFF,    // no line
		0x00,                      // this map
		0x05,                      // args 0 and 2 are refs
		0x87,                      // the four lengths: long, byte, none, short
		0x46, 0x00, 0x02, 0x01,    // id 70, generation 2, the mark
		0x07,                      // 7
		0xFD, 0xFF,                // -3
		0x02,                      // not the back side, always
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(NetRefsWire, TheRefsComeBackForTheClientToTake)
{
	Wire wire;
	WriteRefs(wire, Sample());
	wire.openReader();
	SkipHeader(wire);
	SentRefs got{};
	ASSERT_TRUE(ReadRefs(wire.r, got));
	EXPECT_EQ(got.netid, 0x0102);
	EXPECT_EQ(got.activator, 5);
	EXPECT_EQ(got.lineid, -1);
	EXPECT_EQ(got.refmask, 5);
	EXPECT_TRUE(ComputeRefArgBit(got.refmask, 0));
	EXPECT_EQ(ComputeNetRefID(got.args[0]), 70u);
	EXPECT_TRUE(ComputeNetRefMarked(got.args[0]));
	EXPECT_EQ(ComputeNetRefGen(got.args[0]), 2u);
	EXPECT_FALSE(ComputeRefArgBit(got.refmask, 1));
	EXPECT_EQ(got.args[1], 7);
	EXPECT_EQ(ComputeNetRefID(got.args[2]), 0u) << "a ref not held names nothing";
	EXPECT_EQ(got.args[3], -3);
	EXPECT_FALSE(got.backSide);
	EXPECT_TRUE(got.always);
}

TEST(NetRefsWire, AHostileValueNamesNoActor)
{
	for (int32_t hostile : { -1, INT32_MIN, 0x7FFFFFFF, 0x00FF0000, kNetRefMark })
	{
		SentRefs c = Sample();
		c.args[0] = hostile;
		Wire wire;
		WriteRefs(wire, c);
		wire.openReader();
		SkipHeader(wire);
		SentRefs got{};
		ASSERT_TRUE(ReadRefs(wire.r, got));
		EXPECT_EQ(ComputeNetRefID(got.args[0]), 0u) << hostile;
	}
}

TEST(NetRefsWire, APacketCutInTheArgumentsStaysInBounds)
{
	Wire wire;
	WriteRefs(wire, Sample());
	wire.openReader(15);
	SkipHeader(wire);
	SentRefs got{};
	EXPECT_FALSE(ReadRefs(wire.r, got));
	EXPECT_EQ(got.refmask, 5);
}

TEST(NetRefsWire, GoldenABodyCount)
{
	Wire wire;
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAPLAYERBODY);
	wire.w.WriteByte(3);
	wire.w.WriteByte(255);
	const BYTE expected[] = { 232, 121, 3, 255 };
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
	wire.openReader();
	SkipHeader(wire);
	EXPECT_EQ(wire.r.ReadByte(), 3);
	EXPECT_EQ(wire.r.ReadByte(), 255) << "the count wraps at a byte, as a net ref's generation does";
}
