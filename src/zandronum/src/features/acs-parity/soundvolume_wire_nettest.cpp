// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for SVC2_FUASOUNDVOLUME, ACS SoundVolume on an actor's channel, which Zandronum never sent (features/acs-parity).
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.misc.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_EXTENDEDCOMMAND, SVC2_*
#include "features/sound-amplify/computation/sound_amplify_compute.h"   // ComputeSoundVolumeToWire

#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>

using zx::nettest::Wire;

namespace {

// [Doruk-Aksoy] What the generated FuaSoundVolume::BuildNetCommand writes: the header, the actor's net id, the channel, the volume byte.
void WriteCommand(Wire &wire, unsigned netID, int channel, float volume) {
	wire.w.WriteByte(SVC_EXTENDEDCOMMAND);
	wire.w.WriteByte(SVC2_FUASOUNDVOLUME);
	wire.w.WriteShort(netID);
	wire.w.WriteShort(channel);
	wire.w.WriteByte(ComputeSoundVolumeToWire(volume));
}

// [Doruk-Aksoy] What the generated parser reads after the two header bytes; false when it ran past the packet.
bool ReadCommand(BYTESTREAM_s &r, unsigned &netID, int &channel, float &volume) {
	netID = static_cast<unsigned short>(r.ReadShort());
	channel = r.ReadShort();
	volume = ComputeSoundVolumeFromWire(r.ReadByte());
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(FuaSoundVolumeWire, IsAppendedAfterTheLastExistingCommand) {
	// [Doruk-Aksoy] The ids shipped before it keep their values, and it fits the SVC2 byte.
	EXPECT_EQ(102, SVC2_SETLINEHEALTH);
	EXPECT_EQ(103, SVC2_FUASOUNDVOLUME);
	EXPECT_LE(NUM_SVC2_COMMANDS, 0x100);
}

TEST(FuaSoundVolumeWire, GoldenQuarterVolumeOnTheBody) {
	Wire wire;
	WriteCommand(wire, 0x0123, 4, 0.25f);
	const BYTE expected[] = {
		232, 103,          // SVC_EXTENDEDCOMMAND, SVC2_FUASOUNDVOLUME
		0x23, 0x01,        // the actor's net id
		0x04, 0x00,        // CHAN_BODY
		31,                // 0.25 of 127, truncated
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(FuaSoundVolumeWire, EveryChannelTravelsAsMinusOne) {
	Wire wire;
	WriteCommand(wire, 7, -1, 1.f);
	wire.openReader();
	wire.r.ReadByte();
	wire.r.ReadByte();
	unsigned netID = 0;
	int channel = 0;
	float volume = 0;
	ASSERT_TRUE(ReadCommand(wire.r, netID, channel, volume));
	EXPECT_EQ(7u, netID);
	EXPECT_EQ(-1, channel);
	EXPECT_FLOAT_EQ(1.f, volume);
}

TEST(FuaSoundVolumeWire, AHostileVolumeArrivesInRange) {
	// [Doruk-Aksoy] The byte cannot carry a negative or a NaN volume, and the most it carries is the amplified ceiling.
	for (float v : { -3.f, 0.f, 1.f, 100.f }) {
		Wire wire;
		WriteCommand(wire, 1, 4, v);
		wire.openReader();
		wire.r.ReadByte();
		wire.r.ReadByte();
		unsigned netID = 0;
		int channel = 0;
		float volume = -1;
		ASSERT_TRUE(ReadCommand(wire.r, netID, channel, volume));
		EXPECT_GE(volume, 0.f);
		EXPECT_LE(volume, ZX_MAX_AMPLIFIED_VOLUME + 0.01f);
	}
}

TEST(FuaSoundVolumeWire, APacketCutBeforeTheVolumeStaysInBounds) {
	Wire wire;
	WriteCommand(wire, 1, 4, 0.5f);
	wire.openReader(6);
	wire.r.ReadByte();
	wire.r.ReadByte();
	unsigned netID = 0;
	int channel = 0;
	float volume = 0;
	EXPECT_FALSE(ReadCommand(wire.r, netID, channel, volume));
	EXPECT_EQ(4, channel);
}
