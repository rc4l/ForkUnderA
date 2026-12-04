// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC_DOFLASHFADER, whose last byte says whether the fade ends clear, as A_SetBlend's do (features/decorate-uzdoom).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in SERVERCOMMANDS_DoFlashFader's field order, since the command is hand-written and cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_DOFLASHFADER

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>

using zx::nettest::Wire;

namespace {

// [Doruk-Aksoy] The two colours and alphas, the time, the player and whether it ends clear.
struct Fade {
	float blends[8];
	float time;
	int player;
	bool terminate;
};

// [Doruk-Aksoy] What SERVERCOMMANDS_DoFlashFader writes.
void WriteCommand(Wire &wire, const Fade &f) {
	wire.w.WriteByte(SVC_DOFLASHFADER);
	for (float b : f.blends)
		wire.w.WriteFloat(b);
	wire.w.WriteFloat(f.time);
	wire.w.WriteByte(f.player);
	wire.w.WriteByte(f.terminate);
}

// [Doruk-Aksoy] What client_DoFlashFader reads after the header; false when it ran past the packet.
bool ReadCommand(BYTESTREAM_s &r, Fade &f) {
	for (float &b : f.blends)
		b = r.ReadFloat();
	f.time = r.ReadFloat();
	f.player = r.ReadByte();
	f.terminate = !!r.ReadByte();
	return !(r.pbStream > r.pbStreamEnd);
}

// [Doruk-Aksoy] A_SetBlend("Red", 0, 70, "Red", 0.5): red faded in from nothing to half over two seconds.
Fade RedFadeIn() {
	Fade f = { { 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.5f }, 2.f, 3, true };
	return f;
}

} // namespace

TEST(FlashFaderWire, KeepsItsCommandId) {
	EXPECT_EQ(221, SVC_DOFLASHFADER);
}

TEST(FlashFaderWire, GoldenEndsClearAfterThePlayer) {
	Wire wire;
	WriteCommand(wire, RedFadeIn());
	// [Doruk-Aksoy] The header, nine floats, then the player and the new byte.
	ASSERT_EQ(1u + 9 * 4 + 2, wire.written());
	EXPECT_EQ(221, wire.buf[0]);
	EXPECT_EQ(3, wire.buf[37]);
	EXPECT_EQ(1, wire.buf[38]);
}

TEST(FlashFaderWire, RoundTripsAnEndingFadeAndAnHeldOne) {
	for (bool terminate : { true, false }) {
		Fade sent = RedFadeIn();
		sent.terminate = terminate;
		Wire wire;
		WriteCommand(wire, sent);
		wire.openReader();
		wire.r.ReadByte();
		Fade got = {};
		ASSERT_TRUE(ReadCommand(wire.r, got));
		EXPECT_EQ(terminate, got.terminate);
		EXPECT_FLOAT_EQ(0.5f, got.blends[7]);
		EXPECT_FLOAT_EQ(2.f, got.time);
		EXPECT_EQ(3, got.player);
	}
}

TEST(FlashFaderWire, APacketCutBeforeTheLastByteStaysInBounds) {
	Wire wire;
	WriteCommand(wire, RedFadeIn());
	wire.openReader(38);
	wire.r.ReadByte();
	Fade got = {};
	EXPECT_FALSE(ReadCommand(wire.r, got));
	EXPECT_EQ(3, got.player);
}
