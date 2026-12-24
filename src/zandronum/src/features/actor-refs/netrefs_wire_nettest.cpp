// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUAACSSCRIPTEXECUTEREFS (fua_NamedExecuteRefs) and SVC2_FUAPLAYERBODY, written in the generator's field order (protocolspec/spec.misc.txt) since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/actor-refs/computation/netrefs_compute.h"

#include <gtest/gtest.h>
#include <climits>
#include <cstdint>
#include <cstring>

using zx::nettest::Wire;
using namespace zx::actorrefs;

namespace {

// [Doruk-Aksoy] The command's fields as the generated class holds them.
struct SentRefs { int netid; int activator; int line; bool ref[4]; int args[4]; int gens[4]; bool backSide; };

// [Doruk-Aksoy] The fields the server sets for a script line, a ref mask and the four values each client is sent.
SentRefs Fields(int netid, int activator, int lineid, int mask, const int32_t *sent, bool backSide)
{
	SentRefs c{ netid, activator, ComputeLineToWire(lineid), {}, {}, {}, backSide };
	for (int i = 0; i < 4; ++i)
	{
		c.ref[i] = ComputeRefArgBit(mask, i);
		c.args[i] = ComputeSentArgField(c.ref[i], sent[i]);
		c.gens[i] = ComputeSentGenField(c.ref[i], sent[i]);
	}
	return c;
}

// [Doruk-Aksoy] What the generated FuaACSScriptExecuteRefs::BuildNetCommand writes, header first.
void WriteRefs(Wire &wire, const SentRefs &c)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAACSSCRIPTEXECUTEREFS);
	wire.w.WriteShort(c.netid);
	wire.w.WriteShort(c.activator);
	wire.w.WriteVariable(c.line);
	for (bool b : c.ref)
		wire.w.WriteBit(b);
	for (int a : c.args)
		wire.w.WriteVariable(a);
	for (int g : c.gens)
		wire.w.WriteVariable(g);
	wire.w.WriteBit(c.backSide);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadRefs(BYTESTREAM_s &r, SentRefs &c)
{
	c.netid = r.ReadShort();
	c.activator = static_cast<unsigned short>(r.ReadShort());
	c.line = r.ReadVariable();
	for (bool &b : c.ref)
		b = r.ReadBit();
	for (int &a : c.args)
		a = r.ReadVariable();
	for (int &g : c.gens)
		g = r.ReadVariable();
	c.backSide = r.ReadBit();
	return !(r.pbStream > r.pbStreamEnd);
}

// [Doruk-Aksoy] The values a client takes from what it read.
void Take(const SentRefs &c, int32_t *out)
{
	ComputeNetRefsFromWire(c.args, c.gens, ComputeRefMaskOf(c.ref[0], c.ref[1], c.ref[2], c.ref[3]), out);
}

void SkipHeader(Wire &wire)
{
	wire.r.ReadByte();
	wire.r.ReadByte();
}

// [Doruk-Aksoy] Script 258 by player 4's body with no line, args 0 and 2 refs: a monster's net ref, then 7, then a ref this client does not hold, then a plain -3.
SentRefs Sample()
{
	const int32_t sent[4] = { ComputeNetRefValue(70, 2), 7, 0, -3 };
	return Fields(0x0102, 5, -1, 0x5, sent, false);
}

} // namespace

TEST(NetRefsWire, AreAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(119, SVC2_FUASETVIEWFOG);
	EXPECT_EQ(120, SVC2_FUARESERVED120) << "phase 6a's SVC2_FUAPLAYERWEAPONJUMP";
	EXPECT_EQ(121, SVC2_FUAACSSCRIPTEXECUTEREFS);
	EXPECT_EQ(122, SVC2_FUAPLAYERBODY);
	EXPECT_EQ(SVC2_FUAPLAYERBODY + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(NetRefsWire, GoldenAMonsterRefAndOneNotHeld)
{
	Wire wire;
	WriteRefs(wire, Sample());
	const BYTE expected[] = {
		232, 121,                  // SVC_EXTENDEDCOMMAND, SVC2_FUAACSSCRIPTEXECUTEREFS
		0x02, 0x01,                // the script's net id
		0x05, 0x00,                // the activator's net id
		0x54,                      // bits: no line, refs at 0 and 2, arg 0 a byte
		0x46,                      // id 70
		0x61,                      // bits: arg 1 a byte, arg 2 none, arg 3 a short, generation 0 a byte
		0x07,                      // 7
		0xFD, 0xFF,                // -3
		0x02,                      // generation 2
		0x00,                      // bits: generations 1-3 none, not the back side
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(NetRefsWire, ThreeLowRefsCostHalfAnACSScriptExecute)
{
	const int32_t sent[4] = { ComputeNetRefValue(40, 0), ComputeNetRefValue(41, 0), ComputeNetRefValue(42, 0), 0 };
	Wire wire;
	WriteRefs(wire, Fields(3, 5, -1, 0x7, sent, false));
	EXPECT_EQ(12u, wire.written()) << "ACSScriptExecute with the same three refs as longs is 24";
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
	EXPECT_EQ(ComputeLineFromWire(got.line), -1);
	int32_t took[4];
	Take(got, took);
	EXPECT_EQ(took[0], ComputeNetRefValue(70, 2));
	EXPECT_EQ(took[1], 7);
	EXPECT_EQ(took[2], 0) << "a ref not held names nothing";
	EXPECT_EQ(took[3], -3);
	EXPECT_FALSE(got.backSide);
}

TEST(NetRefsWire, ALineAndGenerationZeroComeBack)
{
	const int32_t sent[4] = { ComputeNetRefValue(0xFFFF, 0), ComputeNetRefValue(300, 255), 9, 0 };
	Wire wire;
	WriteRefs(wire, Fields(7, 0, 0, 0x3, sent, true));
	wire.openReader();
	SkipHeader(wire);
	SentRefs got{};
	ASSERT_TRUE(ReadRefs(wire.r, got));
	EXPECT_EQ(ComputeLineFromWire(got.line), 0) << "line 0 is a line";
	int32_t took[4];
	Take(got, took);
	EXPECT_EQ(took[0], ComputeNetRefValue(0xFFFF, 0)) << "the top id travels as a long and keeps its generation-0 mark";
	EXPECT_TRUE(ComputeNetRefMarked(took[0]));
	EXPECT_EQ(took[1], ComputeNetRefValue(300, 255));
	EXPECT_EQ(took[2], 9);
	EXPECT_TRUE(got.backSide);
}

TEST(NetRefsWire, AHostileFieldNamesNoActor)
{
	for (int hostile : { -1, INT_MIN, INT_MAX, 0x10000, 0 })
	{
		SentRefs c = Sample();
		c.args[0] = hostile;
		Wire wire;
		WriteRefs(wire, c);
		wire.openReader();
		SkipHeader(wire);
		SentRefs got{};
		ASSERT_TRUE(ReadRefs(wire.r, got));
		int32_t took[4];
		Take(got, took);
		EXPECT_EQ(took[0], 0) << hostile;
	}
	for (int hostile : { -1, 0x100, INT_MAX })
	{
		SentRefs c = Sample();
		c.gens[0] = hostile;
		Wire wire;
		WriteRefs(wire, c);
		wire.openReader();
		SkipHeader(wire);
		SentRefs got{};
		ASSERT_TRUE(ReadRefs(wire.r, got));
		int32_t took[4];
		Take(got, took);
		EXPECT_EQ(took[0], 0) << "generation " << hostile;
	}
}

TEST(NetRefsWire, APacketCutInTheArgumentsStaysInBounds)
{
	Wire wire;
	WriteRefs(wire, Sample());
	wire.openReader(10);
	SkipHeader(wire);
	SentRefs got{};
	EXPECT_FALSE(ReadRefs(wire.r, got));
	EXPECT_TRUE(got.ref[0]);
	EXPECT_TRUE(got.ref[2]);
}

TEST(NetRefsWire, GoldenABodyCount)
{
	Wire wire;
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAPLAYERBODY);
	wire.w.WriteByte(3);
	wire.w.WriteByte(255);
	const BYTE expected[] = { 232, 122, 3, 255 };
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
	wire.openReader();
	SkipHeader(wire);
	EXPECT_EQ(wire.r.ReadByte(), 3);
	EXPECT_EQ(wire.r.ReadByte(), 255) << "the count wraps at a byte, as a net ref's generation does";
}
