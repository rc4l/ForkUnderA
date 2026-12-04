// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUASOUNDPITCH (A_SoundPitch) and SVC2_FUASOUNDACTORAT (A_StartSound's startTime), features/decorate-uzdoom.
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/decorate-uzdoom/computation/actionparams_compute.h"   // the wire clamps
#include "features/sound-amplify/computation/sound_amplify_compute.h"    // ComputeSoundVolumeToWire

#include <gtest/gtest.h>
#include <cstring>
#include <limits>
#include <string>

using zx::nettest::Wire;

namespace {

struct SentPitch { int netId; int channel; int pitch; };
struct SentAt { int netId; int channel; const char *sound; int volume; int attenuation; int pitch; float startTime; bool ifNotPlaying; };

// [Doruk-Aksoy] What the generated FuaSoundPitch::BuildNetCommand writes: the header, the actor's net id, the channel, the pitch.
void WritePitch(Wire &wire, const SentPitch &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASOUNDPITCH);
	wire.w.WriteShort(c.netId);
	wire.w.WriteShort(c.channel);
	wire.w.WriteShort(c.pitch);
}

// [Doruk-Aksoy] What the generated FuaSoundActorAt::BuildNetCommand writes: SoundActor's fields, then the start time and the if-not-playing bit.
void WriteAt(Wire &wire, const SentAt &c) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASOUNDACTORAT);
	wire.w.WriteShort(c.netId);
	wire.w.WriteShort(c.channel);
	wire.w.WriteString(c.sound);
	wire.w.WriteByte(c.volume);
	wire.w.WriteByte(c.attenuation);
	wire.w.WriteShort(c.pitch);
	wire.w.WriteFloat(c.startTime);
	wire.w.WriteBit(c.ifNotPlaying);
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes, with the client's clamp; false when it ran past the packet.
bool ReadPitch(BYTESTREAM_s &r, SentPitch &c) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.channel = r.ReadShort();
	c.pitch = ComputeChannelPitchFromWire(r.ReadShort());
	return !(r.pbStream > r.pbStreamEnd);
}

bool ReadAt(BYTESTREAM_s &r, SentAt &c, std::string &sound) {
	c.netId = static_cast<unsigned short>(r.ReadShort());
	c.channel = r.ReadShort();
	sound = r.ReadString();
	c.volume = r.ReadByte();
	c.attenuation = r.ReadByte();
	c.pitch = r.ReadShort();
	c.startTime = ComputeStartTimeFromWire(r.ReadFloat());
	c.ifNotPlaying = r.ReadBit();
	return !(r.pbStream > r.pbStreamEnd);
}

void SkipHeader(Wire &wire) {
	wire.r.ReadByte();
	wire.r.ReadByte();
}

} // namespace

TEST(FuaSoundPitchWire, AreAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before them keep their values, and they fit the SVC2 byte.
	EXPECT_EQ(108, SVC2_SETTHINGVIEWANGLES);
	EXPECT_EQ(109, SVC2_FUASOUNDPITCH);
	EXPECT_EQ(110, SVC2_FUASOUNDACTORAT);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaSoundPitchWire, GoldenOctaveUpOnTheWeapon) {
	Wire wire;
	WritePitch(wire, { 0x0123, 1, 256 });
	const BYTE expected[] = {
		232, 109,          // SVC_EXTENDEDCOMMAND, SVC2_FUASOUNDPITCH
		0x23, 0x01,        // the actor's net id
		0x01, 0x00,        // CHAN_WEAPON
		0x00, 0x01,        // 256, twice the normal 128
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(FuaSoundPitchWire, AHostilePitchArrivesPlayable) {
	for (int sent : { 0, -1, -32768 }) {
		Wire wire;
		WritePitch(wire, { 1, 4, sent });
		wire.openReader();
		SkipHeader(wire);
		SentPitch got{};
		ASSERT_TRUE(ReadPitch(wire.r, got));
		EXPECT_EQ(1, got.pitch);
	}
}

TEST(FuaSoundPitchWire, APacketCutBeforeThePitchStaysInBounds) {
	Wire wire;
	WritePitch(wire, { 1, 4, 128 });
	wire.openReader(6);
	SkipHeader(wire);
	SentPitch got{};
	EXPECT_FALSE(ReadPitch(wire.r, got));
	EXPECT_EQ(4, got.channel);
}

TEST(FuaSoundActorAtWire, GoldenHalfASecondIn) {
	Wire wire;
	WriteAt(wire, { 7, 6, "a", ComputeSoundVolumeToWire(1.f), 1, -1, 0.5f, true });
	const BYTE expected[] = {
		232, 110,                  // SVC_EXTENDEDCOMMAND, SVC2_FUASOUNDACTORAT
		0x07, 0x00,                // the actor's net id
		0x06, 0x00,                // CHAN_6
		'a', 0x00,                 // the sound's name
		127, 1,                    // volume, ATTN_NORM
		0xFF, 0xFF,                // the sound's own pitch
		0x00, 0x00, 0x00, 0x3F,    // 0.5f
		0x01,                      // the if-not-playing bit, on
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(FuaSoundActorAtWire, RoundTripsEveryField) {
	Wire wire;
	WriteAt(wire, { 0x1234, 2 | 16, "weapons/pistol", 64, 2, 200, 1.25f, false });
	wire.openReader();
	SkipHeader(wire);
	SentAt got{};
	std::string sound;
	ASSERT_TRUE(ReadAt(wire.r, got, sound));
	EXPECT_EQ(0x1234, got.netId);
	EXPECT_EQ(2 | 16, got.channel);
	EXPECT_EQ("weapons/pistol", sound);
	EXPECT_EQ(64, got.volume);
	EXPECT_EQ(2, got.attenuation);
	EXPECT_EQ(200, got.pitch);
	EXPECT_FLOAT_EQ(1.25f, got.startTime);
	EXPECT_FALSE(got.ifNotPlaying);
}

TEST(FuaSoundActorAtWire, AHostileStartTimeArrivesBounded) {
	for (float sent : { -1.f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() }) {
		Wire wire;
		WriteAt(wire, { 1, 4, "x", 127, 1, -1, sent, false });
		wire.openReader();
		SkipHeader(wire);
		SentAt got{};
		std::string sound;
		ASSERT_TRUE(ReadAt(wire.r, got, sound));
		EXPECT_GE(got.startTime, 0.f);
		EXPECT_LE(got.startTime, 86400.f);
	}
}

TEST(FuaSoundActorAtWire, APacketCutInTheStartTimeStaysInBounds) {
	Wire wire;
	WriteAt(wire, { 1, 4, "x", 127, 1, -1, 2.f, true });
	wire.openReader(12);
	SkipHeader(wire);
	SentAt got{};
	std::string sound;
	EXPECT_FALSE(ReadAt(wire.r, got, sound));
	EXPECT_EQ("x", sound);
}
