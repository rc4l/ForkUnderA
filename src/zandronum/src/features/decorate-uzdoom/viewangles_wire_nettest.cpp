// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SETTHINGVIEWANGLES (A_SetViewAngle and the rest) and SetThingSpriteOrientation's offset (A_SpriteOffset), features/decorate-uzdoom.
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_*, SVC2_*

#include <gtest/gtest.h>
#include <cstring>

using zx::nettest::Wire;

namespace {

// [Doruk-Aksoy] network.h's SpriteOrientationFlag, which this test cannot include without the engine.
enum { kOrientRoll = 1, kOrientOffset = 2, kOrientSpriteAngles = 4, kOrientVisibleRotation = 8 };

struct SentViewAngles { int netId; int yaw; int pitch; int roll; };
struct SentOrientation { int netId; int flags; int roll; float offsetX; float offsetY; float spriteAngle; float spriteRotation; float visible[4]; };

// [Doruk-Aksoy] What the generated SetThingViewAngles::BuildNetCommand writes: an Actor is its net id as a short, each angle a Long.
void WriteViewAngles(Wire &wire, const SentViewAngles &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETTHINGVIEWANGLES);
	wire.w.WriteShort(c.netId);
	wire.w.WriteLong(c.yaw);
	wire.w.WriteLong(c.pitch);
	wire.w.WriteLong(c.roll);
}

// [Doruk-Aksoy] What SetThingSpriteOrientation writes: the flag byte, the roll's top 16 bits under ROLL, the two offsets as floats under OFFSET.
void WriteOrientation(Wire &wire, const SentOrientation &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SETTHINGSPRITEORIENTATION);
	wire.w.WriteShort(c.netId);
	wire.w.WriteByte(c.flags);
	if (c.flags & kOrientRoll)
		wire.w.WriteShort(c.roll);
	if (c.flags & kOrientOffset) {
		wire.w.WriteFloat(c.offsetX);
		wire.w.WriteFloat(c.offsetY);
	}
	if (c.flags & kOrientSpriteAngles) {
		wire.w.WriteFloat(c.spriteAngle);
		wire.w.WriteFloat(c.spriteRotation);
	}
	if (c.flags & kOrientVisibleRotation)
		for (float v : c.visible)
			wire.w.WriteFloat(v);
}

// [Doruk-Aksoy] What the generated parsers read after the header; false when they ran past the packet.
bool ReadViewAngles(BYTESTREAM_s &r, SentViewAngles &c) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.yaw = r.ReadLong();
	c.pitch = r.ReadLong();
	c.roll = r.ReadLong();
	return !(r.pbStream > r.pbStreamEnd);
}

bool ReadOrientation(BYTESTREAM_s &r, SentOrientation &c) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.flags = r.ReadByte();
	c.roll = (c.flags & kOrientRoll) ? r.ReadShort() : 0;
	c.offsetX = (c.flags & kOrientOffset) ? r.ReadFloat() : 0.f;
	c.offsetY = (c.flags & kOrientOffset) ? r.ReadFloat() : 0.f;
	c.spriteAngle = (c.flags & kOrientSpriteAngles) ? r.ReadFloat() : 0.f;
	c.spriteRotation = (c.flags & kOrientSpriteAngles) ? r.ReadFloat() : 0.f;
	for (float &v : c.visible) v = (c.flags & kOrientVisibleRotation) ? r.ReadFloat() : 0.f;
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(ViewAnglesWire, IsAppendedAfterTheLastExistingCommand) {
	EXPECT_EQ(107, SVC2_SETTHINGSPRITEFRAME);
	EXPECT_EQ(108, SVC2_SETTHINGVIEWANGLES);
	EXPECT_EQ(72, SVC2_SETTHINGSPRITEORIENTATION);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(ViewAnglesWire, GoldenThreeAngles) {
	Wire wire;
	WriteViewAngles(wire, { 0x0203, 0x40000000, -0x0B60B60B, 0x01020304 });
	const BYTE bytes[] = {
		232, 108,                      // SVC_EXTENDEDCOMMAND, SVC2_SETTHINGVIEWANGLES
		0x03, 0x02,                    // the thing's net id
		0x00, 0x00, 0x00, 0x40,        // yaw 90 degrees
		0xF5, 0x49, 0x9F, 0xF4,        // pitch -16 degrees
		0x04, 0x03, 0x02, 0x01,        // roll
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(ViewAnglesWire, RoundTripsEveryAngle) {
	for (int angle : { 0, 1, -1, 0x7fffffff, static_cast<int>(0x80000000u) }) {
		Wire wire;
		WriteViewAngles(wire, { 0xffff, angle, angle ^ 0x0f0f, angle ^ 0x5555 });
		wire.openReader();
		ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
		ASSERT_EQ(SVC2_SETTHINGVIEWANGLES, wire.r.ReadByte());
		SentViewAngles got;
		ASSERT_TRUE(ReadViewAngles(wire.r, got));
		EXPECT_EQ(0xffff, got.netId);
		EXPECT_EQ(angle, got.yaw);
		EXPECT_EQ(angle ^ 0x0f0f, got.pitch);
		EXPECT_EQ(angle ^ 0x5555, got.roll);
	}
}

TEST(ViewAnglesWire, ATruncatedViewAnglesIsCaught) {
	Wire wire;
	WriteViewAngles(wire, { 9, 1, 2, 3 });
	wire.openReader(13);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGVIEWANGLES, wire.r.ReadByte());
	SentViewAngles got;
	EXPECT_FALSE(ReadViewAngles(wire.r, got));
}

TEST(SpriteOffsetWire, GoldenAnOffsetAlone) {
	Wire wire;
	WriteOrientation(wire, { 0x0010, kOrientOffset, 0, 12.f, -4.f });
	const BYTE bytes[] = {
		232, 72,                       // SVC_EXTENDEDCOMMAND, SVC2_SETTHINGSPRITEORIENTATION
		0x10, 0x00,                    // the thing's net id
		kOrientOffset,                 // SPRITEORIENT_OFFSET, no roll
		0x00, 0x00, 0x40, 0x41,        // offset x 12.0
		0x00, 0x00, 0x80, 0xC0,        // offset y -4.0
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(SpriteOffsetWire, RollAndOffsetRoundTripTogether) {
	Wire wire;
	WriteOrientation(wire, { 77, kOrientRoll | kOrientOffset, 0x4000, -0.5f, 300.25f });
	wire.openReader();
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGSPRITEORIENTATION, wire.r.ReadByte());
	SentOrientation got;
	ASSERT_TRUE(ReadOrientation(wire.r, got));
	EXPECT_EQ(0x4000, got.roll);
	EXPECT_EQ(-0.5f, got.offsetX);
	EXPECT_EQ(300.25f, got.offsetY);
}

TEST(SpriteOffsetWire, AnOffsetCutInsideItsSecondFloatIsCaught) {
	Wire wire;
	WriteOrientation(wire, { 5, kOrientOffset, 0, 1.f, 2.f });
	wire.openReader(10);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGSPRITEORIENTATION, wire.r.ReadByte());
	SentOrientation got;
	EXPECT_FALSE(ReadOrientation(wire.r, got));
}

TEST(SpriteAnglesWire, GoldenTheSpriteAnglesAlone) {
	Wire wire;
	WriteOrientation(wire, { 0x0010, kOrientSpriteAngles, 0, 0.f, 0.f, 90.f, -45.f });
	const BYTE bytes[] = {
		232, 72,                       // SVC_EXTENDEDCOMMAND, SVC2_SETTHINGSPRITEORIENTATION
		0x10, 0x00,                    // the thing's net id
		kOrientSpriteAngles,           // SPRITEORIENT_SPRITEANGLES alone
		0x00, 0x00, 0xB4, 0x42,        // SpriteAngle 90.0
		0x00, 0x00, 0x34, 0xC2,        // SpriteRotation -45.0
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(SpriteAnglesWire, FollowTheOffsetAndRoundTripWithIt) {
	Wire wire;
	WriteOrientation(wire, { 9, kOrientOffset | kOrientSpriteAngles, 0, 3.f, 4.f, 270.5f, 12.25f });
	wire.openReader();
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGSPRITEORIENTATION, wire.r.ReadByte());
	SentOrientation got;
	ASSERT_TRUE(ReadOrientation(wire.r, got));
	EXPECT_EQ(3.f, got.offsetX);
	EXPECT_EQ(4.f, got.offsetY);
	EXPECT_EQ(270.5f, got.spriteAngle);
	EXPECT_EQ(12.25f, got.spriteRotation);
}

TEST(SpriteAnglesWire, ARotationCutShortIsCaught) {
	Wire wire;
	WriteOrientation(wire, { 5, kOrientSpriteAngles, 0, 0.f, 0.f, 1.f, 2.f });
	wire.openReader(10);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGSPRITEORIENTATION, wire.r.ReadByte());
	SentOrientation got;
	EXPECT_FALSE(ReadOrientation(wire.r, got));
}

TEST(VisibleRotationWire, GoldenTheRangeAlone) {
	Wire wire;
	WriteOrientation(wire, { 0x0010, kOrientVisibleRotation, 0, 0.f, 0.f, 0.f, 0.f, { -45.f, 45.f, -90.f, 90.f } });
	const BYTE bytes[] = {
		232, 72,                       // SVC_EXTENDEDCOMMAND, SVC2_SETTHINGSPRITEORIENTATION
		0x10, 0x00,                    // the thing's net id
		kOrientVisibleRotation,        // SPRITEORIENT_VISIBLEROTATION alone
		0x00, 0x00, 0x34, 0xC2,        // VisibleStartAngle -45.0
		0x00, 0x00, 0x34, 0x42,        // VisibleEndAngle 45.0
		0x00, 0x00, 0xB4, 0xC2,        // VisibleStartPitch -90.0
		0x00, 0x00, 0xB4, 0x42,        // VisibleEndPitch 90.0
	};
	ASSERT_EQ(sizeof(bytes), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), bytes, sizeof(bytes)));
}

TEST(VisibleRotationWire, FollowsTheSpriteAnglesAndRoundTripsWithThem) {
	Wire wire;
	WriteOrientation(wire, { 9, kOrientSpriteAngles | kOrientVisibleRotation, 0, 0.f, 0.f, 270.5f, 12.25f, { 10.f, 20.5f, -30.f, 40.25f } });
	wire.openReader();
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGSPRITEORIENTATION, wire.r.ReadByte());
	SentOrientation got;
	ASSERT_TRUE(ReadOrientation(wire.r, got));
	EXPECT_EQ(270.5f, got.spriteAngle);
	EXPECT_EQ(12.25f, got.spriteRotation);
	EXPECT_EQ(10.f, got.visible[0]);
	EXPECT_EQ(20.5f, got.visible[1]);
	EXPECT_EQ(-30.f, got.visible[2]);
	EXPECT_EQ(40.25f, got.visible[3]);
}

TEST(VisibleRotationWire, ARangeCutShortIsCaught) {
	Wire wire;
	WriteOrientation(wire, { 5, kOrientVisibleRotation, 0, 0.f, 0.f, 0.f, 0.f, { 1.f, 2.f, 3.f, 4.f } });
	wire.openReader(18);
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SETTHINGSPRITEORIENTATION, wire.r.ReadByte());
	SentOrientation got;
	EXPECT_FALSE(ReadOrientation(wire.r, got));
}
