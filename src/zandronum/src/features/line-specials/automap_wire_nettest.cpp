// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETLINEAUTOMAPSTYLE and SVC2_SETLINEMAPPED, Line_SetAutomapStyle's style and Line_SetAutomapFlags' mapped change (features/line-specials).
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

// [Doruk-Aksoy] Both commands are a line and one byte, the style or whether it is mapped.
void WriteLineByte(Wire &wire, int command, int line, int value) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(command);
	wire.w.WriteLong(line);
	wire.w.WriteByte(value);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadLineByte(BYTESTREAM_s &r, int &line, int &value) {
	line = r.ReadLong();
	value = r.ReadByte();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(LineAutomapWire, AreAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before them keep their values, and they fit the SVC2 byte.
	EXPECT_EQ(95, SVC2_SPAWNPARTICLE);
	EXPECT_EQ(96, SVC2_SETLINEAUTOMAPSTYLE);
	EXPECT_EQ(97, SVC2_SETLINEMAPPED);
	EXPECT_EQ(SVC2_SETLINEMAPPED + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(LineAutomapWire, GoldenAStyleAndAMappedLine) {
	Wire style;
	WriteLineByte(style, SVC2_SETLINEAUTOMAPSTYLE, 0x0102, 7);
	const BYTE styleBytes[] = { 232, 96, 0x02, 0x01, 0x00, 0x00, 7 };
	ASSERT_EQ(sizeof(styleBytes), style.written());
	EXPECT_EQ(0, std::memcmp(style.buf.data(), styleBytes, sizeof(styleBytes)));

	Wire mapped;
	WriteLineByte(mapped, SVC2_SETLINEMAPPED, 70000, 1);
	const BYTE mappedBytes[] = { 232, 97, 0x70, 0x11, 0x01, 0x00, 1 };
	ASSERT_EQ(sizeof(mappedBytes), mapped.written());
	EXPECT_EQ(0, std::memcmp(mapped.buf.data(), mappedBytes, sizeof(mappedBytes)));
}

TEST(LineAutomapWire, RoundTripsEveryLineAndValue) {
	for (int command : { SVC2_SETLINEAUTOMAPSTYLE, SVC2_SETLINEMAPPED })
		for (int line : { 0, 1, 255, 256, 32767, 32768, 70000 })
			for (int value : { 0, 1, 13, 255 }) {
				Wire wire;
				WriteLineByte(wire, command, line, value);
				wire.openReader();
				ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
				ASSERT_EQ(command, wire.r.ReadByte());
				int gotLine = -1, gotValue = -1;
				ASSERT_TRUE(ReadLineByte(wire.r, gotLine, gotValue));
				EXPECT_EQ(line, gotLine);
				EXPECT_EQ(value, gotValue);
			}
}

TEST(LineAutomapWire, ATruncatedPacketIsRefused) {
	Wire full;
	WriteLineByte(full, SVC2_SETLINEAUTOMAPSTYLE, 3, 7);
	// [Doruk-Aksoy] Cut anywhere before the last byte, the reader runs past the packet rather than inventing a line or a style.
	for (size_t cut = 2; cut < full.written(); cut++) {
		Wire wire;
		WriteLineByte(wire, SVC2_SETLINEAUTOMAPSTYLE, 3, 7);
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		int line = 0, value = 0;
		EXPECT_FALSE(ReadLineByte(wire.r, line, value)) << cut;
	}
}
