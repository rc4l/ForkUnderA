// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Wire tests for ThruBits on SVC_SETTHINGPROPERTY (features/thru-bits), which carries APROP_FUA_ThruBits to clients and late joiners.
// [Doruk-Aksoy] Modelled on BYTESTREAM_s in the generator's field order (protocolspec/spec.things.txt), since the generated dispatcher cannot be unit-linked (netcode-testing skill).

#include "doomtype.h"        // BYTE/USHORT and friends (must precede networkshared.h)
#include "networkshared.h"   // BYTESTREAM_s
#include "wire_nettest.h"     // zx::nettest::Wire
#include "network_enums.h"   // SVC_SETTHINGPROPERTY

#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>

using zx::nettest::Wire;

namespace {

// [Doruk-Aksoy] p_acs.h's APROP_FUA_ThruBits, which the property's Byte must hold.
constexpr int kThruBitsProperty = 56;

// [Doruk-Aksoy] What the generated SetThingProperty::BuildNetCommand writes: the header, the actor's net id, the property, the value.
void WriteCommand(Wire &wire, unsigned netID, int property, uint32_t bits) {
	wire.w.WriteByte(SVC_SETTHINGPROPERTY);
	wire.w.WriteShort(netID);
	wire.w.WriteByte(property);
	wire.w.WriteLong(static_cast<int>(bits));
}

// [Doruk-Aksoy] What the generated parser reads after the header byte; false when it ran past the packet.
bool ReadCommand(BYTESTREAM_s &r, unsigned &netID, int &property, uint32_t &bits) {
	netID = static_cast<unsigned short>(r.ReadShort());
	property = r.ReadByte();
	bits = static_cast<uint32_t>(r.ReadLong());
	return !(r.pbStream > r.pbStreamEnd);
}

} // namespace

TEST(ThruBitsWire, GoldenEveryBitSurvives) {
	// [Doruk-Aksoy] The top and bottom groups both arrive, so all 32 of UZDoom's groups travel.
	Wire wire;
	WriteCommand(wire, 0x0123, kThruBitsProperty, 0x80000001u);
	const BYTE expected[] = {
		SVC_SETTHINGPROPERTY,
		0x23, 0x01,                // the actor's net id
		56,                        // APROP_FUA_ThruBits
		0x01, 0x00, 0x00, 0x80,    // the groups, little-endian
	};
	ASSERT_EQ(sizeof(expected), wire.written());
	EXPECT_EQ(0, std::memcmp(wire.buf.data(), expected, sizeof(expected)));
}

TEST(ThruBitsWire, RoundTripsNoneAndAll) {
	for (uint32_t bits : { 0u, 1u, 0xFFFFFFFFu }) {
		Wire wire;
		WriteCommand(wire, 7, kThruBitsProperty, bits);
		wire.openReader();
		wire.r.ReadByte();
		unsigned netID = 0;
		int property = 0;
		uint32_t got = 12345;
		ASSERT_TRUE(ReadCommand(wire.r, netID, property, got));
		EXPECT_EQ(7u, netID);
		EXPECT_EQ(kThruBitsProperty, property);
		EXPECT_EQ(bits, got);
	}
}

TEST(ThruBitsWire, APacketCutInTheValueStaysInBounds) {
	Wire wire;
	WriteCommand(wire, 1, kThruBitsProperty, 3);
	wire.openReader(6);
	wire.r.ReadByte();
	unsigned netID = 0;
	int property = 0;
	uint32_t bits = 0;
	EXPECT_FALSE(ReadCommand(wire.r, netID, property, bits));
	EXPECT_EQ(kThruBitsProperty, property);
}
