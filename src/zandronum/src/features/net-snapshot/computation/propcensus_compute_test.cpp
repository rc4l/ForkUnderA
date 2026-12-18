// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: propcensus_compute_test.cpp
//
// Description: Tests for propcensus_compute: the tally by class, the order
// (most slots first, the lower class id breaking a tie), the per-bit counts,
// an unnamed class, and what happens with no room and no input; and the sends
// by class, noted and ordered.
//
//-----------------------------------------------------------------------------

#include "propcensus_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

namespace
{

SnapPropSlotSeen Slot( unsigned short classId, unsigned int flags )
{
	SnapPropSlotSeen s;
	s.classId = classId;
	s.flags = flags;
	return s;
}

// [Kaori-Chani] A class's sends, with nothing moved by bit.
SnapPropClassSends Sends( unsigned short classId, unsigned int resent, unsigned int taken )
{
	SnapPropClassSends s = {};
	s.classId = classId;
	s.resent = resent;
	s.taken = taken;
	return s;
}

} // namespace

TEST( ComputePropClassCensus, NoSlotsNameNoClass )
{
	SnapPropClassCount out[4];
	unsigned int n = 99;
	ComputePropClassCensus( nullptr, 0, out, 4, n );
	EXPECT_EQ( 0u, n );
	const SnapPropSlotSeen seen[] = { Slot( 7, 1 ) };
	n = 99;
	ComputePropClassCensus( seen, 0, out, 4, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputePropClassCensus( seen, 1, nullptr, 4, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputePropClassCensus( seen, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}

TEST( ComputePropClassCensus, OneClassCountsItsSlotsAndItsBits )
{
	// [Kaori-Chani] Bits 0 and 3 on one slot, bit 0 alone on another, bit 4 (args) on a third,
	// and bits 10 and 15 of the high byte on a fourth.
	const SnapPropSlotSeen seen[] = { Slot( 12, 0x09 ), Slot( 12, 0x01 ), Slot( 12, 0x10 ),
		Slot( 12, 0x8400 ) };
	SnapPropClassCount out[4];
	unsigned int n = 0;
	ComputePropClassCensus( seen, 4, out, 4, n );
	ASSERT_EQ( 1u, n );
	EXPECT_EQ( 12, out[0].classId );
	EXPECT_EQ( 4u, out[0].slots );
	EXPECT_EQ( 2u, out[0].byBit[0] );
	EXPECT_EQ( 0u, out[0].byBit[1] );
	EXPECT_EQ( 0u, out[0].byBit[2] );
	EXPECT_EQ( 1u, out[0].byBit[3] );
	EXPECT_EQ( 1u, out[0].byBit[4] );
	EXPECT_EQ( 0u, out[0].byBit[5] );
	EXPECT_EQ( 1u, out[0].byBit[10] );
	EXPECT_EQ( 1u, out[0].byBit[15] );
}

TEST( ComputePropClassCensus, TheClassWithTheMostSlotsComesFirst )
{
	const SnapPropSlotSeen seen[] = { Slot( 5, 1 ), Slot( 9, 1 ), Slot( 9, 2 ), Slot( 9, 4 ),
		Slot( 3, 1 ), Slot( 3, 1 ) };
	SnapPropClassCount out[6];
	unsigned int n = 0;
	ComputePropClassCensus( seen, 6, out, 6, n );
	ASSERT_EQ( 3u, n );
	EXPECT_EQ( 9, out[0].classId );
	EXPECT_EQ( 3u, out[0].slots );
	EXPECT_EQ( 3, out[1].classId );
	EXPECT_EQ( 2u, out[1].slots );
	EXPECT_EQ( 5, out[2].classId );
	EXPECT_EQ( 1u, out[2].slots );
	EXPECT_EQ( 1u, out[0].byBit[0] );
	EXPECT_EQ( 1u, out[0].byBit[1] );
	EXPECT_EQ( 1u, out[0].byBit[2] );
}

TEST( ComputePropClassCensus, EqualCountsGoByClassIdAndAnUnnamedClassIsOneOfThem )
{
	// Class 0 is a slot whose entity could not be named; it counts as its own class, and with
	// the same count it sorts ahead of the named ones.
	const SnapPropSlotSeen seen[] = { Slot( 40, 1 ), Slot( 8, 1 ), Slot( 0, 1 ) };
	SnapPropClassCount out[3];
	unsigned int n = 0;
	ComputePropClassCensus( seen, 3, out, 3, n );
	ASSERT_EQ( 3u, n );
	EXPECT_EQ( 0, out[0].classId );
	EXPECT_EQ( 8, out[1].classId );
	EXPECT_EQ( 40, out[2].classId );
	EXPECT_EQ( 1u, out[0].slots );
	EXPECT_EQ( 1u, out[1].slots );
	EXPECT_EQ( 1u, out[2].slots );
}

TEST( ComputePropClassCensus, AClassThatDoesNotFitIsDroppedAndTheRestStillCount )
{
	// Room for two classes: the third class seen is dropped, slots and all.
	const SnapPropSlotSeen seen[] = { Slot( 1, 1 ), Slot( 2, 1 ), Slot( 3, 1 ), Slot( 2, 2 ) };
	SnapPropClassCount out[2];
	unsigned int n = 0;
	ComputePropClassCensus( seen, 4, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 2, out[0].classId );
	EXPECT_EQ( 2u, out[0].slots );
	EXPECT_EQ( 1u, out[0].byBit[0] );
	EXPECT_EQ( 1u, out[0].byBit[1] );
	EXPECT_EQ( 1, out[1].classId );
	EXPECT_EQ( 1u, out[1].slots );
}

// [Kaori-Chani] A slot taken counts its bytes and no bits; a re-send counts its bytes and each
// bit it moved.
TEST( ComputePropSendNote, ATakenSlotAndAReSendCountTheirBytesAndOnlyAReSendItsBits )
{
	SnapPropClassSends c = Sends( 4, 0, 0 );
	ComputePropSendNote( c, true, 0x0400, 30 );
	EXPECT_EQ( 1u, c.taken );
	EXPECT_EQ( 0u, c.resent );
	EXPECT_EQ( 30u, c.bytes );
	EXPECT_EQ( 0u, c.byBit[10] );
	ComputePropSendNote( c, false, 0x0401, 40 );
	ComputePropSendNote( c, false, 0x0400, 40 );
	EXPECT_EQ( 1u, c.taken );
	EXPECT_EQ( 2u, c.resent );
	EXPECT_EQ( 110u, c.bytes );
	EXPECT_EQ( 1u, c.byBit[0] );
	EXPECT_EQ( 2u, c.byBit[10] );
	EXPECT_EQ( 0u, c.byBit[15] );
}

TEST( ComputePropSendCensus, NoInputOrNoRoomNamesNoClass )
{
	const SnapPropClassSends byClass[] = { Sends( 1, 1, 0 ) };
	SnapPropClassSends out[2];
	unsigned int n = 99;
	ComputePropSendCensus( nullptr, 1, out, 2, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputePropSendCensus( byClass, 1, nullptr, 2, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputePropSendCensus( byClass, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}

// [Kaori-Chani] A class that sent nothing is left out; the rest go most re-sends first, then most
// taken, then by class id.
TEST( ComputePropSendCensus, MostReSendsFirstThenMostTakenThenTheLowerClassId )
{
	const SnapPropClassSends byClass[] = { Sends( 0, 0, 0 ), Sends( 1, 2, 0 ), Sends( 2, 9, 1 ),
		Sends( 3, 2, 5 ), Sends( 4, 0, 3 ), Sends( 5, 2, 0 ) };
	SnapPropClassSends out[6];
	unsigned int n = 0;
	ComputePropSendCensus( byClass, 6, out, 6, n );
	ASSERT_EQ( 5u, n );
	EXPECT_EQ( 2, out[0].classId );
	EXPECT_EQ( 3, out[1].classId );
	EXPECT_EQ( 1, out[2].classId );
	EXPECT_EQ( 5, out[3].classId );
	EXPECT_EQ( 4, out[4].classId );
	EXPECT_EQ( 9u, out[0].resent );
	EXPECT_EQ( 3u, out[4].taken );
}

// [Kaori-Chani] With room for two, the two that sort first are kept whatever order they came in.
TEST( ComputePropSendCensus, AFullListKeepsTheClassesThatSortFirst )
{
	const SnapPropClassSends byClass[] = { Sends( 1, 1, 0 ), Sends( 2, 5, 0 ), Sends( 3, 0, 1 ),
		Sends( 4, 7, 0 ) };
	SnapPropClassSends out[2];
	unsigned int n = 0;
	ComputePropSendCensus( byClass, 4, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 4, out[0].classId );
	EXPECT_EQ( 2, out[1].classId );
}

// [Kaori-Chani] A third flags byte's field is counted on its own bit, past the 16 of the first two.
TEST( ComputePropClassCensus, AThirdFlagsByteBitIsCounted )
{
	const SnapPropSlotSeen seen[] = { Slot( 7, 1u << 16 ), Slot( 7, ( 1u << 21 ) | 1u ) };
	SnapPropClassCount out[2];
	unsigned int n = 0;
	ComputePropClassCensus( seen, 2, out, 2, n );
	ASSERT_EQ( 1u, n );
	EXPECT_EQ( 2u, out[0].slots );
	EXPECT_EQ( 1u, out[0].byBit[16] );
	EXPECT_EQ( 1u, out[0].byBit[21] );
	EXPECT_EQ( 1u, out[0].byBit[0] );
}

// [Kaori-Chani] A fourth flags byte's field is counted on its own bit, the top one included.
TEST( ComputePropClassCensus, AFourthFlagsByteBitIsCounted )
{
	const SnapPropSlotSeen seen[] = { Slot( 3, 1u << 24 ), Slot( 3, ( 1u << 31 ) | ( 1u << 24 ) ) };
	SnapPropClassCount out[1];
	unsigned int n = 0;
	ComputePropClassCensus( seen, 2, out, 1, n );
	ASSERT_EQ( 1u, n );
	EXPECT_EQ( 2u, out[0].byBit[24] );
	EXPECT_EQ( 1u, out[0].byBit[31] );
	SnapPropClassSends c;
	memset( &c, 0, sizeof( c ) );
	ComputePropSendNote( c, false, 1u << 31, 9 );
	EXPECT_EQ( 1u, c.byBit[31] );
}
