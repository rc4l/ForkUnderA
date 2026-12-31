// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUASETLINEPORTALTARGET, Line_SetPortalTarget's line and where its portal leads now (features/portals).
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

// [Doruk-Aksoy] The line and its destination, each a Long, -1 for nowhere.
void WriteTarget(Wire &wire, int line, int destination) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASETLINEPORTALTARGET);
	wire.w.WriteLong(line);
	wire.w.WriteLong(destination);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadTarget(BYTESTREAM_s &r, int &line, int &destination) {
	line = r.ReadLong();
	destination = r.ReadLong();
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(PortalTargetWire, IsAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before it keep their values, and it fits the SVC2 byte.
	EXPECT_EQ(122, SVC2_FUAPLAYERBODY);
	EXPECT_EQ(123, SVC2_FUASETLINEPORTALTARGET);
	EXPECT_EQ(SVC2_FUASETLINEPORTALTARGET + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(PortalTargetWire, GoldenARetargetAndNowhere) {
	Wire to;
	WriteTarget(to, 0x0102, 70000);
	const BYTE toBytes[] = { 232, 123, 0x02, 0x01, 0x00, 0x00, 0x70, 0x11, 0x01, 0x00 };
	ASSERT_EQ(sizeof(toBytes), to.written());
	EXPECT_EQ(0, std::memcmp(to.buf.data(), toBytes, sizeof(toBytes)));

	Wire nowhere;
	WriteTarget(nowhere, 3, -1);
	const BYTE nowhereBytes[] = { 232, 123, 3, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF };
	ASSERT_EQ(sizeof(nowhereBytes), nowhere.written());
	EXPECT_EQ(0, std::memcmp(nowhere.buf.data(), nowhereBytes, sizeof(nowhereBytes)));
}

TEST(PortalTargetWire, RoundTripsEveryLineAndDestination) {
	for (int line : { 0, 1, 255, 256, 32767, 32768, 70000 })
		for (int destination : { -1, 0, 1, 32768, 70000 }) {
			Wire wire;
			WriteTarget(wire, line, destination);
			wire.openReader();
			ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
			ASSERT_EQ(SVC2_FUASETLINEPORTALTARGET, wire.r.ReadByte());
			int gotLine = -2, gotDestination = -2;
			ASSERT_TRUE(ReadTarget(wire.r, gotLine, gotDestination));
			EXPECT_EQ(line, gotLine);
			EXPECT_EQ(destination, gotDestination);
		}
}

TEST(PortalTargetWire, ATruncatedPacketIsRefused) {
	Wire full;
	WriteTarget(full, 3, 9);
	// [Doruk-Aksoy] Cut anywhere before the last byte, the reader runs past the packet rather than inventing a line or a destination.
	for (size_t cut = 2; cut < full.written(); cut++) {
		Wire wire;
		WriteTarget(wire, 3, 9);
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		int line = 0, destination = 0;
		EXPECT_FALSE(ReadTarget(wire.r, line, destination)) << cut;
	}
}
