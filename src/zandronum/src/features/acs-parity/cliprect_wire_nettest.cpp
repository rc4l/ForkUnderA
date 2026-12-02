// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC_PRINTHUDMESSAGE's clip rectangle block, which now carries SetHUDClipRect's aspect flag (UZDoom's HandleAspect).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.print.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>

using zx::nettest::Wire;

namespace {

struct ClipRect { int left, top, width, height; bool aspect; };

// [Doruk-Aksoy] The clip rectangle block and the wrap width after it, as the generator writes them: four Shorts, a Bool as a packed bit, a Short.
void WriteClip(Wire &wire, const ClipRect &clip, int wrapWidth) {
	wire.w.WriteShort(clip.left);
	wire.w.WriteShort(clip.top);
	wire.w.WriteShort(clip.width);
	wire.w.WriteShort(clip.height);
	wire.w.WriteBit(clip.aspect);
	wire.w.WriteShort(wrapWidth);
}

// [Doruk-Aksoy] What the generated parser reads; false when it ran past the packet.
bool ReadClip(BYTESTREAM_s &r, ClipRect &clip, int &wrapWidth) {
	clip.left = static_cast<short>(r.ReadShort());
	clip.top = static_cast<short>(r.ReadShort());
	clip.width = static_cast<short>(r.ReadShort());
	clip.height = static_cast<short>(r.ReadShort());
	clip.aspect = r.ReadBit();
	wrapWidth = static_cast<short>(r.ReadShort());
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(ClipRectWire, GoldenAspectOffTakesOneByte) {
	Wire wire;
	WriteClip(wire, { 10, 20, 300, 200, false }, 0x140);
	const BYTE expected[] = {
		0x0A, 0x00, 0x14, 0x00,        // left, top
		0x2C, 0x01, 0xC8, 0x00,        // width, height
		0x00,                          // the aspect bit, off
		0x40, 0x01,                    // the wrap width after it
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(ClipRectWire, GoldenAspectOnSetsTheLowBit) {
	Wire wire;
	WriteClip(wire, { 0, 0, 64, 32, true }, 0);
	const BYTE expected[] = { 0, 0, 0, 0, 64, 0, 32, 0, 0x01, 0, 0 };
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(ClipRectWire, RoundTripsNegativeCornersAndBothFlags) {
	for (const bool aspect : { false, true }) {
		Wire wire;
		WriteClip(wire, { -16, -8, 320, 240, aspect }, -1);
		wire.openReader();
		ClipRect got{};
		int wrap = 0;
		ASSERT_TRUE(ReadClip(wire.r, got, wrap));
		EXPECT_EQ(-16, got.left);
		EXPECT_EQ(-8, got.top);
		EXPECT_EQ(320, got.width);
		EXPECT_EQ(240, got.height);
		EXPECT_EQ(aspect, got.aspect);
		EXPECT_EQ(-1, wrap);
	}
}

TEST(ClipRectWire, APacketCutAtTheBitStaysInBounds) {
	// [Doruk-Aksoy] Cut right after the four Shorts: the bit reads a zero byte and the wrap width runs past the end without reading out of bounds.
	Wire wire;
	WriteClip(wire, { 1, 2, 3, 4, true }, 5);
	wire.openReader(8);
	ClipRect got{};
	int wrap = 0;
	EXPECT_FALSE(ReadClip(wire.r, got, wrap));
	EXPECT_EQ(4, got.height);
	EXPECT_FALSE(got.aspect);
}
