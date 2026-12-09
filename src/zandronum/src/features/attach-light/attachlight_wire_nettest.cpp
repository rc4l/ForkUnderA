// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUATHINGUSERLIGHT and SVC2_FUAREMOVETHINGUSERLIGHT, the lights A_AttachLight* put on an actor (features/attach-light).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstring>
#include <string>

using zx::nettest::Wire;

namespace {

struct SentLight { int netId; const char *id; const char *def; int type; int color; int radius1; int radius2; int flags; };

// [Doruk-Aksoy] What the generated FuaThingUserLight::BuildNetCommand writes, field by field.
void WriteLight(Wire &wire, const SentLight &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUATHINGUSERLIGHT);
	wire.w.WriteShort(c.netId);
	wire.w.WriteString(c.id);
	wire.w.WriteString(c.def);
	wire.w.WriteByte(c.type);
	wire.w.WriteLong(c.color);
	wire.w.WriteLong(c.radius1);
	wire.w.WriteLong(c.radius2);
	wire.w.WriteShort(c.flags);
}

void WriteRemove(Wire &wire, int netId, const char *id) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUAREMOVETHINGUSERLIGHT);
	wire.w.WriteShort(netId);
	wire.w.WriteString(id);
}

struct ReadLightRow { int netId; std::string id, def; int type; int color; int radius1; int radius2; int flags; };

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadLight(BYTESTREAM_s &r, ReadLightRow &c) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.id = r.ReadString();
	c.def = r.ReadString();
	c.type = r.ReadByte();
	c.color = r.ReadLong();
	c.radius1 = r.ReadLong();
	c.radius2 = r.ReadLong();
	c.flags = r.ReadShort();
	return !(r.pbStream > r.pbStreamEnd);
}

void SkipHeader(Wire &wire) {
	wire.r.ReadByte();
	wire.r.ReadByte();
}

} // namespace

TEST(FuaThingUserLightWire, AreAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before them keep their values, and they fit the SVC2 byte.
	EXPECT_EQ(111, SVC2_FUASETPLAYERPSPRITELAYER);
	EXPECT_EQ(SVC2_FUATHINGSTICK + 1, SVC2_FUATHINGUSERLIGHT);
	EXPECT_EQ(SVC2_FUATHINGUSERLIGHT + 1, SVC2_FUAREMOVETHINGUSERLIGHT);
	// [Kaori-Chani] Not the last, as net-snapshot's sector skybox command now follows them.
	EXPECT_LT(SVC2_FUAREMOVETHINGUSERLIGHT, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaThingUserLightWire, GoldenARedPointLightByDescription) {
	Wire wire;
	WriteLight(wire, { 0x0102, "a", "", 0, 0x00FF0000, 64, 32, 64 });
	const BYTE expected[] = {
		232, static_cast<BYTE>(SVC2_FUATHINGUSERLIGHT),   // SVC_EXTENDEDCOMMAND, the command
		0x02, 0x01,                // the actor's net id
		'a', 0x00,                 // the light's id
		0x00,                      // no GLDEFS name: described
		0x00,                      // PointLight
		0x00, 0x00, 0xFF, 0x00,    // red
		64, 0, 0, 0,               // radius1
		32, 0, 0, 0,               // radius2
		64, 0x00,                  // the spot flag
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(FuaThingUserLightWire, RoundTripsEveryField) {
	Wire wire;
	WriteLight(wire, { 0xFFFE, "torch", "BIGREDTORCH", 4, 0x7F123456, -5, 1 << 20, 0x1FF });
	wire.openReader();
	SkipHeader(wire);
	ReadLightRow got{};
	ASSERT_TRUE(ReadLight(wire.r, got));
	EXPECT_EQ(0xFFFE, got.netId);
	EXPECT_EQ("torch", got.id);
	EXPECT_EQ("BIGREDTORCH", got.def);
	EXPECT_EQ(4, got.type);
	EXPECT_EQ(0x7F123456, got.color);
	EXPECT_EQ(-5, got.radius1);
	EXPECT_EQ(1 << 20, got.radius2);
	EXPECT_EQ(0x1FF, got.flags);
}

TEST(FuaThingUserLightWire, APacketCutInTheSizesStaysInBounds) {
	Wire wire;
	WriteLight(wire, { 1, "x", "", 0, 0xFFFFFF, 10, 20, 0 });
	wire.openReader(14);
	SkipHeader(wire);
	ReadLightRow got{};
	EXPECT_FALSE(ReadLight(wire.r, got));
	EXPECT_EQ("x", got.id);
}

TEST(FuaRemoveThingUserLightWire, GoldenAndRoundTrip) {
	Wire wire;
	WriteRemove(wire, 7, "glow");
	const BYTE expected[] = {
		232, static_cast<BYTE>(SVC2_FUAREMOVETHINGUSERLIGHT),
		0x07, 0x00,
		'g', 'l', 'o', 'w', 0x00,
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
	wire.openReader();
	SkipHeader(wire);
	EXPECT_EQ(7, static_cast<unsigned short>(wire.r.ReadShort()));
	EXPECT_EQ(std::string("glow"), wire.r.ReadString());
	EXPECT_FALSE(wire.r.pbStream > wire.r.pbStreamEnd);
}
