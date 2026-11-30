// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC_EARTHQUAKE (features/quake): the centre's net id, the sound's name, then ComputeWriteQuake's fields, as
// sv_commands.cpp writes them and client_EarthQuake reads them back with ComputeReadQuake.

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EARTHQUAKE
#include "features/quake/computation/quake_compute.h"

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>

using zx::nettest::Wire;
using namespace zx::quake;

namespace {

struct Sink
{
	BYTESTREAM_s &w;
	void shortValue(int v) { w.WriteShort(v); }
	void longValue(int v) { w.WriteLong(v); }
	void floatValue(float v) { w.WriteFloat(v); }
};

struct Source
{
	BYTESTREAM_s &r;
	int shortValue() { return r.ReadShort(); }
	int longValue() { return r.ReadLong(); }
	float floatValue() { return r.ReadFloat(); }
};

QuakeWire Rolling()
{
	QuakeWire q;
	q.intensity[0] = 512; q.intensity[1] = 384; q.intensity[2] = 0;
	q.duration = 70;
	q.tremorRadius = 640.f;
	q.flags = kWave | k3D | kGroundOnly;
	q.waveSpeed[0] = 1.f; q.waveSpeed[1] = 2.f; q.waveSpeed[2] = 0.5f;
	q.falloff = 128.f;
	q.highpoint = 20;
	q.rollIntensity = 3.f; q.rollWave = 1.5f;
	return q;
}

void WriteCommand(Wire &wire, int netId, const char *sound, const QuakeWire &q)
{
	wire.w.WriteByte(SVC_EARTHQUAKE);
	wire.w.WriteShort(netId);
	wire.w.WriteString(sound);
	Sink sink = { wire.w };
	ComputeWriteQuake(sink, q);
}

} // namespace

// [Doruk-Aksoy] The layout byte by byte: the id, the name, three intensities and the duration as shorts, then the radius, flags, waves, falloff, high point and roll.
TEST(QuakeWire, TheFieldsInOrder)
{
	Wire wire;
	WriteCommand(wire, 0x1234, "q", Rolling());
	const BYTE head[] = { SVC_EARTHQUAKE, 0x34, 0x12, 'q', 0, 0x00, 0x02, 0x80, 0x01, 0x00, 0x00, 70, 0x00 };
	ASSERT_GE(wire.written(), sizeof(head));
	EXPECT_EQ(0, memcmp(head, wire.bytes().data(), sizeof(head)));
	// [Doruk-Aksoy] 13 bytes of header, 4 radius, 4 flags, 12 waves, 4 falloff, 2 high point, 8 roll.
	EXPECT_EQ(sizeof(head) + 4 + 4 + 12 + 4 + 2 + 8, wire.written());
}

TEST(QuakeWire, ReadsBackWhatWasSent)
{
	Wire wire;
	const QuakeWire sent = Rolling();
	WriteCommand(wire, 77, "world/quake", sent);
	wire.openReader();
	BYTESTREAM_s &r = wire.r;
	EXPECT_EQ(SVC_EARTHQUAKE, r.ReadByte());
	EXPECT_EQ(77, r.ReadShort());
	EXPECT_STREQ("world/quake", r.ReadString());
	Source source = { r };
	QuakeWire got;
	ComputeReadQuake(source, got);
	for (int k = 0; k < 3; k++)
	{
		EXPECT_EQ(sent.intensity[k], got.intensity[k]);
		EXPECT_EQ(sent.waveSpeed[k], got.waveSpeed[k]);
	}
	EXPECT_EQ(sent.duration, got.duration);
	EXPECT_EQ(sent.tremorRadius, got.tremorRadius);
	EXPECT_EQ(sent.flags, got.flags);
	EXPECT_EQ(sent.falloff, got.falloff);
	EXPECT_EQ(sent.highpoint, got.highpoint);
	EXPECT_EQ(sent.rollIntensity, got.rollIntensity);
	EXPECT_EQ(sent.rollWave, got.rollWave);
	EXPECT_FALSE(r.pbStream > r.pbStreamEnd);
}

// [Doruk-Aksoy] A packet cut short reads its missing fields as the stream's -1 sentinel, never past its end.
TEST(QuakeWire, ACutPacketStaysInBounds)
{
	Wire wire;
	WriteCommand(wire, 77, "q", Rolling());
	wire.openReader(8);
	BYTESTREAM_s &r = wire.r;
	r.ReadByte();
	r.ReadShort();
	r.ReadString();
	Source source = { r };
	QuakeWire got;
	ComputeReadQuake(source, got);
	EXPECT_EQ(512, got.intensity[0]);
	EXPECT_EQ(-1, got.intensity[1]);
	EXPECT_EQ(-1, got.highpoint);
}
