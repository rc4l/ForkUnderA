// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETSECTORHEALTH and SVC2_SETLINEHEALTH, a sector's parts' and a line's health (features/destructible).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct SentSector { int sector; int floor, ceiling, part3d; };
struct SentLine { int line; int health; };

void WriteSector(Wire &wire, const SentSector &s) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETSECTORHEALTH);
	wire.w.WriteLong(s.sector);
	wire.w.WriteLong(s.floor);
	wire.w.WriteLong(s.ceiling);
	wire.w.WriteLong(s.part3d);
}

void WriteLine(Wire &wire, const SentLine &l) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETLINEHEALTH);
	wire.w.WriteLong(l.line);
	wire.w.WriteLong(l.health);
}

// [Doruk-Aksoy] What the generated parsers read after the two header bytes; false when they ran past the packet.
bool ReadSector(BYTESTREAM_s &r, SentSector &s) {
	s.sector = r.ReadLong();
	s.floor = r.ReadLong();
	s.ceiling = r.ReadLong();
	s.part3d = r.ReadLong();
	return !(r.pbStream > r.pbStreamEnd);
}

bool ReadLine(BYTESTREAM_s &r, SentLine &l) {
	l.line = r.ReadLong();
	l.health = r.ReadLong();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(DestructibleWire, AreAppendedAfterTheLastExistingCommands) {
	// [Doruk-Aksoy] The ids shipped before them keep their values, and they fit the SVC2 byte.
	EXPECT_EQ(100, SVC2_SETSECTORFOGDENSITY);
	EXPECT_EQ(101, SVC2_SETSECTORHEALTH);
	EXPECT_EQ(102, SVC2_SETLINEHEALTH);
	EXPECT_EQ(SVC2_SETLINEHEALTH + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(DestructibleWire, GoldenASectorsPartsAndALine) {
	Wire sector;
	WriteSector(sector, { 0x0102, 50, 0, 300 });
	const BYTE sectorBytes[] = {
		232, 101,                      // SVC_EXTENDEDCOMMAND, SVC2_SETSECTORHEALTH
		0x02, 0x01, 0x00, 0x00,        // the sector
		0x32, 0x00, 0x00, 0x00,        // the floor's health, 50
		0x00, 0x00, 0x00, 0x00,        // the ceiling's, none
		0x2c, 0x01, 0x00, 0x00,        // a 3D floor's, 300
	};
	ASSERT_EQ(sizeof(sectorBytes), sector.written());
	EXPECT_EQ(0, std::memcmp(sector.buf.data(), sectorBytes, sizeof(sectorBytes)));
	Wire line;
	WriteLine(line, { 7, 99999 });
	const BYTE lineBytes[] = {
		232, 102,                      // SVC_EXTENDEDCOMMAND, SVC2_SETLINEHEALTH
		0x07, 0x00, 0x00, 0x00,        // the line
		0x9f, 0x86, 0x01, 0x00,        // its health, 99999, past a short
	};
	ASSERT_EQ(sizeof(lineBytes), line.written());
	EXPECT_EQ(0, std::memcmp(line.buf.data(), lineBytes, sizeof(lineBytes)));
}

TEST(DestructibleWire, RoundTripEveryHealth) {
	for (int health : { 0, 1, 255, 65536, 0x7fffffff }) {
		Wire sector;
		WriteSector(sector, { 70000, health, health / 2, health / 3 });
		sector.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, sector.r.ReadByte());
		ASSERT_EQ(SVC2_SETSECTORHEALTH, sector.r.ReadByte());
		SentSector gotSector;
		ASSERT_TRUE(ReadSector(sector.r, gotSector));
		EXPECT_EQ(70000, gotSector.sector);
		EXPECT_EQ(health, gotSector.floor);
		EXPECT_EQ(health / 2, gotSector.ceiling);
		EXPECT_EQ(health / 3, gotSector.part3d);
		Wire line;
		WriteLine(line, { 70000, health });
		line.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, line.r.ReadByte());
		ASSERT_EQ(SVC2_SETLINEHEALTH, line.r.ReadByte());
		SentLine gotLine;
		ASSERT_TRUE(ReadLine(line.r, gotLine));
		EXPECT_EQ(health, gotLine.health);
	}
}

TEST(DestructibleWire, ATruncatedPacketIsRefused) {
	Wire full;
	WriteSector(full, { 3, 50, 40, 30 });
	// [Doruk-Aksoy] Cut anywhere before the last health ends, the reader runs past the packet rather than inventing one.
	for (size_t cut = 2; cut < full.written(); cut++) {
		Wire wire;
		WriteSector(wire, { 3, 50, 40, 30 });
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		SentSector got;
		EXPECT_FALSE(ReadSector(wire.r, got)) << cut;
	}
	Wire fullLine;
	WriteLine(fullLine, { 3, 50 });
	for (size_t cut = 2; cut < fullLine.written(); cut++) {
		Wire wire;
		WriteLine(wire, { 3, 50 });
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		SentLine got;
		EXPECT_FALSE(ReadLine(wire.r, got)) << cut;
	}
}
