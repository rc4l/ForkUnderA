// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_SPAWNPARTICLE, a particle a server script's ACS SpawnParticle made (features/acs-parity).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*

#include <gtest/gtest.h>
#include <cstddef>
#include <cstdint>
#include <cstring>

using zx::nettest::Wire;

namespace {

// [Doruk-Aksoy] The command's fields in the spec's order.
struct SentParticle
{
	int32_t color;
	int bright, ttl;
	float alpha, fadestep, size, sizestep;
	int32_t place[9];   // [Doruk-Aksoy] x, y, z, then the velocity's and the acceleration's
};

void WriteParticle(Wire &wire, const SentParticle &p)
{
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_SPAWNPARTICLE);
	wire.w.WriteLong(p.color);
	wire.w.WriteByte(p.bright);
	wire.w.WriteByte(p.ttl);
	wire.w.WriteFloat(p.alpha);
	wire.w.WriteFloat(p.fadestep);
	wire.w.WriteFloat(p.size);
	wire.w.WriteFloat(p.sizestep);
	for (int32_t v : p.place) wire.w.WriteLong(v);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadParticle(BYTESTREAM_s &r, SentParticle &p)
{
	p.color = r.ReadLong();
	p.bright = r.ReadByte();
	p.ttl = r.ReadByte();
	p.alpha = r.ReadFloat();
	p.fadestep = r.ReadFloat();
	p.size = r.ReadFloat();
	p.sizestep = r.ReadFloat();
	for (int32_t &v : p.place) v = r.ReadLong();
	return !(r.pbStream > r.pbStreamEnd);
}

SentParticle Red()
{
	return { 0xFF0000, 1, 255, 1.f, 0.f, 64.f, 1.f, { 1 << 16, 2 << 16, 41 << 16, 0, 0, 0, 0, 0, -1 } };
}

} // namespace

TEST(ParticleWire, IsAppendedAfterTheLastExistingCommand)
{
	EXPECT_EQ(94, SVC2_SETSECTORTERRAIN);
	EXPECT_EQ(95, SVC2_SPAWNPARTICLE);
	EXPECT_EQ(SVC2_SPAWNPARTICLE + 1, NUM_SVC2_COMMANDS);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(ParticleWire, GoldenAGrowingRedParticle)
{
	Wire wire;
	WriteParticle(wire, Red());
	const BYTE expected[] = {
		232, 95,                    // SVC_EXTENDEDCOMMAND, SVC2_SPAWNPARTICLE
		0x00, 0x00, 0xFF, 0x00,     // 0xFF0000
		1, 255,                     // fullbright, 255 tics
		0x00, 0x00, 0x80, 0x3F,     // alpha 1
		0x00, 0x00, 0x00, 0x00,     // no fade
		0x00, 0x00, 0x80, 0x42,     // size 64
		0x00, 0x00, 0x80, 0x3F,     // a unit bigger a tic
		0x00, 0x00, 0x01, 0x00,  0x00, 0x00, 0x02, 0x00,  0x00, 0x00, 0x29, 0x00,   // at 1, 2, 41 in ACS fixed point
		0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,
		0xFF, 0xFF, 0xFF, 0xFF,     // the last acceleration, -1
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(ParticleWire, RoundTripsTheFloatsBitForBit)
{
	SentParticle sent = Red();
	sent.alpha = 128 / 255.f;
	sent.fadestep = 1.f / 35;
	sent.sizestep = -1.f / 255;
	sent.color = 0xFFFFFF;
	sent.place[0] = INT32_MIN;
	sent.place[8] = INT32_MAX;
	Wire wire;
	WriteParticle(wire, sent);
	wire.openReader();
	ASSERT_EQ(SVC_EXTENDEDCOMMAND, wire.r.ReadByte());
	ASSERT_EQ(SVC2_SPAWNPARTICLE, wire.r.ReadByte());
	SentParticle got = {};
	ASSERT_TRUE(ReadParticle(wire.r, got));
	EXPECT_EQ(0, std::memcmp(&sent.alpha, &got.alpha, sizeof(float)));
	EXPECT_EQ(0, std::memcmp(&sent.fadestep, &got.fadestep, sizeof(float)));
	EXPECT_EQ(0, std::memcmp(&sent.sizestep, &got.sizestep, sizeof(float)));
	EXPECT_EQ(sent.color, got.color);
	EXPECT_EQ(sent.ttl, got.ttl);
	for (int k = 0; k < 9; k++) EXPECT_EQ(sent.place[k], got.place[k]) << k;
}

TEST(ParticleWire, ATruncatedPacketIsRefused)
{
	Wire full;
	WriteParticle(full, Red());
	for (size_t cut = 2; cut < full.written(); cut++)
	{
		Wire wire;
		WriteParticle(wire, Red());
		wire.openReader(cut);
		wire.r.ReadByte();
		wire.r.ReadByte();
		SentParticle got = {};
		EXPECT_FALSE(ReadParticle(wire.r, got)) << cut;
	}
}
