// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Wire tests for SVC2_FUAMISSILEMARK, the mark of a missile whose explosion no client runs, its fields in the generator's order (protocolspec/spec.weapons.txt), whose dispatcher can't be linked.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"    // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentMark { int type, index, at[3]; bool flat, ceiling, anchorCeiling; int travel[3]; };

void WriteMark(Wire &wire, const SentMark &m)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAMISSILEMARK);
	wire.w.WriteShort(m.type);
	wire.w.WriteLong(m.index);
	for (int at : m.at)
		wire.w.WriteLong(at);
	wire.w.WriteBit(m.flat);
	if (!m.flat)
		return;
	wire.w.WriteBit(m.ceiling);
	wire.w.WriteBit(m.anchorCeiling);
	for (int t : m.travel)
		wire.w.WriteShort(t);
}

// [MGOOOOOO] As the generated parser reads it, false when it ran past the packet.
bool ReadMark(BYTESTREAM_s &r, SentMark &m)
{
	m.type = r.ReadShort();
	m.index = r.ReadLong();
	for (int &at : m.at)
		at = r.ReadLong();
	m.flat = r.ReadBit();
	if (m.flat)
	{
		m.ceiling = r.ReadBit();
		m.anchorCeiling = r.ReadBit();
		for (int &t : m.travel)
			t = r.ReadShort();
	}
	return !(r.pbStream > r.pbStreamEnd);
}

const SentMark kWall = { 0x0102, 70000, { -65536, 131072, 196608 }, false, false, false, { 0, 0, 0 } };
const SentMark kCeiling = { 0x0102, 5, { 65536, 0, -65536 }, true, true, false, { 32767, -32767, 1 } };

} // namespace

TEST(FuaMissileMarkWire, IsAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(125, SVC2_FUATHINGENDED);
	EXPECT_EQ(126, SVC2_FUAMISSILEMARK);
	EXPECT_LT(SVC2_FUAMISSILEMARK, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaMissileMarkWire, GoldenAWallsMark)
{
	Wire wire;
	WriteMark(wire, kWall);
	const BYTE bytes[] = {
		232, 126,				// SVC_EXTENDEDCOMMAND, SVC2_FUAMISSILEMARK
		0x02, 0x01,				// the missile's class
		0x70, 0x11, 0x01, 0x00,	// the side it struck
		0x00, 0x00, 0xFF, 0xFF,	// where
		0x00, 0x00, 0x02, 0x00,
		0x00, 0x00, 0x03, 0x00,
		0,						// not a flat, so nothing more
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(FuaMissileMarkWire, GoldenACeilingsMark)
{
	Wire wire;
	WriteMark(wire, kCeiling);
	const BYTE bytes[] = {
		232, 126,
		0x02, 0x01,
		0x05, 0x00, 0x00, 0x00,	// the sector
		0x00, 0x00, 0x01, 0x00,	// where, the height over the plane that holds it
		0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0xFF, 0xFF,
		3,						// a flat, a ceiling, held by the floor's plane
		0xFF, 0x7F,				// which way the missile went
		0x01, 0x80,
		0x01, 0x00,
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(FuaMissileMarkWire, RoundTripsAWallAndEveryKindOfFlat)
{
	for (int kind = 0; kind < 5; ++kind)
	{
		SentMark sent = (kind == 4) ? kWall : kCeiling, got{};
		if (kind < 4)
		{
			sent.ceiling = (kind & 1) != 0;
			sent.anchorCeiling = (kind & 2) != 0;
		}
		Wire wire;
		WriteMark(wire, sent);
		wire.openReader();
		wire.r.ReadByte();
		wire.r.ReadByte();
		ASSERT_TRUE(ReadMark(wire.r, got));
		EXPECT_EQ(wire.r.pbStreamEnd, wire.r.pbStream);
		EXPECT_EQ(sent.type, got.type);
		EXPECT_EQ(sent.index, got.index);
		EXPECT_EQ(0, std::memcmp(sent.at, got.at, sizeof(sent.at)));
		EXPECT_EQ(sent.flat, got.flat);
		EXPECT_EQ(sent.ceiling, got.ceiling);
		EXPECT_EQ(sent.anchorCeiling, got.anchorCeiling);
		EXPECT_EQ(0, std::memcmp(sent.travel, got.travel, sizeof(sent.travel)));
	}
}

TEST(FuaMissileMarkWire, ACutPacketReadsAsShort)
{
	for (const SentMark &mark : { kWall, kCeiling })
	{
		Wire wire;
		WriteMark(wire, mark);
		for (size_t n = 2; n < wire.written(); ++n)
		{
			SentMark got{};
			wire.openReader(n);
			wire.r.ReadByte();
			wire.r.ReadByte();
			EXPECT_FALSE(ReadMark(wire.r, got)) << n;
		}
	}
}
