// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for SVC2_FUATHINGENDED, the spawning states an actor ran in the tic it went, its fields in the generator's order (protocolspec/spec.misc.txt), whose dispatcher can't be linked.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>
#include <vector>

using zx::nettest::Wire;

namespace {

struct SentState { int state, angle; };
struct SentEnded { int netid, type, tic, at[3]; bool still; std::vector<SentState> states; };

void WriteEnded(Wire &wire, const SentEnded &e)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUATHINGENDED);
	wire.w.WriteShort(e.netid);
	wire.w.WriteShort(e.type);
	wire.w.WriteShort(e.tic);
	for (int at : e.at)
		wire.w.WriteLong(at);
	wire.w.WriteBit(e.still);
	wire.w.WriteByte(static_cast<int>(e.states.size()));
	for (const SentState &s : e.states)
	{
		wire.w.WriteShort(s.state);
		wire.w.WriteShort(s.angle);
	}
}

// [MGOOOOOO] As the generated parser reads it, its words cast as the unsigned fields hold them, false when it ran past the packet.
bool ReadEnded(BYTESTREAM_s &r, SentEnded &e)
{
	e.netid = static_cast<unsigned short>(r.ReadShort());
	e.type = r.ReadShort();
	e.tic = static_cast<unsigned short>(r.ReadShort());
	for (int &at : e.at)
		at = r.ReadLong();
	e.still = r.ReadBit();
	e.states.resize(r.ReadByte());
	for (SentState &s : e.states)
	{
		s.state = static_cast<unsigned short>(r.ReadShort());
		s.angle = static_cast<unsigned short>(r.ReadShort());
	}
	return !(r.pbStream > r.pbStreamEnd);
}

// [MGOOOOOO] A thing at (-1, 2, 3) that ran state 5 facing north and one past a signed word facing southeast.
SentEnded Sample() { return { 0x0102, 0x0304, 0x0506, { -65536, 131072, 196608 }, true, { { 5, 0x4000 }, { 0x9001, 0xE000 } } }; }

} // namespace

TEST(FuaThingEndedWire, IsAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(122, SVC2_FUAPLAYERBODY);
	EXPECT_EQ(125, SVC2_FUATHINGENDED);
	EXPECT_LT(SVC2_FUATHINGENDED, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaThingEndedWire, GoldenAStillThingsTwoStates)
{
	Wire wire;
	WriteEnded(wire, Sample());
	const BYTE bytes[] = {
		232, 125,				// SVC_EXTENDEDCOMMAND, SVC2_FUATHINGENDED
		0x02, 0x01,				// the id it had
		0x04, 0x03,				// its class
		0x06, 0x05,				// the tic, as that tic's snapshot is stamped
		0x00, 0x00, 0xFF, 0xFF,	// where it stood
		0x00, 0x00, 0x02, 0x00,
		0x00, 0x00, 0x03, 0x00,
		1,						// it had no velocity
		2,						// the states, each with the angle it ran at
		0x05, 0x00, 0x00, 0x40,
		0x01, 0x90, 0x00, 0xE0,
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

// [MGOOOOOO] One command tells up to 255 states, its count being a byte.
TEST(FuaThingEndedWire, RoundTripsAsManyStatesAsOneCommandTells)
{
	for (size_t count : { size_t(0), size_t(1), size_t(255) })
	{
		SentEnded sent = Sample(), got{};
		sent.states.clear();
		for (size_t i = 0; i < count; ++i)
			sent.states.push_back({ static_cast<int>(0xFFFE - i), static_cast<int>(i * 257) });
		sent.still = (count == 1);
		Wire wire;
		WriteEnded(wire, sent);
		wire.openReader();
		wire.r.ReadByte();
		wire.r.ReadByte();
		ASSERT_TRUE(ReadEnded(wire.r, got));
		EXPECT_EQ(wire.r.pbStreamEnd, wire.r.pbStream);
		EXPECT_EQ(sent.netid, got.netid);
		EXPECT_EQ(sent.type, got.type);
		EXPECT_EQ(sent.tic, got.tic);
		EXPECT_EQ(0, std::memcmp(sent.at, got.at, sizeof(sent.at)));
		EXPECT_EQ(sent.still, got.still);
		ASSERT_EQ(count, got.states.size());
		for (size_t i = 0; i < count; ++i)
		{
			EXPECT_EQ(sent.states[i].state, got.states[i].state);
			EXPECT_EQ(sent.states[i].angle, got.states[i].angle);
		}
	}
}

// [MGOOOOOO] A packet cut among its states reads as short, so a client runs nothing of it.
TEST(FuaThingEndedWire, ACutPacketReadsAsShort)
{
	const size_t throughTheCount = 22;
	Wire wire;
	WriteEnded(wire, Sample());
	ASSERT_LT(throughTheCount, wire.written());
	for (size_t n = throughTheCount; n < wire.written(); ++n)
	{
		SentEnded got{};
		wire.openReader(n);
		wire.r.ReadByte();
		wire.r.ReadByte();
		EXPECT_FALSE(ReadEnded(wire.r, got)) << n;
	}
}
