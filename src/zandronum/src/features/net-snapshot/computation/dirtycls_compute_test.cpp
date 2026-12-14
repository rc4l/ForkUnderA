// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: dirtycls_compute_test.cpp
//
// Description: Tests for the dirty census by class's pure helpers.
//
//-----------------------------------------------------------------------------

#include "dirtycls_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A record counts once, each of its groups once with its bytes, and no others.
TEST( SnapshotDirtyClassCensus, ARecordTalliesItsGroups )
{
	SnapDirtyClassTally t = {};
	unsigned int bytes[SNAPDC_GROUPS] = {};
	bytes[0] = 6;
	bytes[4] = 3;
	bytes[7] = 9;
	ComputeDirtyClassNote( t, ( 1u << 0 ) | ( 1u << 4 ), bytes );
	ComputeDirtyClassNote( t, 1u << 4, bytes );
	EXPECT_EQ( 2u, t.records );
	EXPECT_EQ( 12u, t.bytes );
	EXPECT_EQ( 1u, t.grpRecs[0] );
	EXPECT_EQ( 6u, t.grpBytes[0] );
	EXPECT_EQ( 2u, t.grpRecs[4] );
	EXPECT_EQ( 6u, t.grpBytes[4] );
	EXPECT_EQ( 0u, t.grpRecs[7] );
	EXPECT_EQ( 0u, t.grpBytes[7] );
}

// [Kaori-Chani] Without byte counts a record still counts, and a mask past the groups is ignored.
TEST( SnapshotDirtyClassCensus, NoBytesOrStrayBitsAddNoBytes )
{
	SnapDirtyClassTally t = {};
	ComputeDirtyClassNote( t, ( 1u << 2 ) | ( 1u << SNAPDC_GROUPS ), nullptr );
	EXPECT_EQ( 1u, t.records );
	EXPECT_EQ( 0u, t.bytes );
	EXPECT_EQ( 1u, t.grpRecs[2] );
}

// [Kaori-Chani] The top group has most bytes, the first of a tie, and a class with none has none.
TEST( SnapshotDirtyClassCensus, TheTopGroupHasMostBytes )
{
	SnapDirtyClassTally t = {};
	EXPECT_EQ( -1, ComputeDirtyClassTopGroup( t ) );
	t.grpRecs[3] = 1;
	EXPECT_EQ( 3, ComputeDirtyClassTopGroup( t ) ) << "a group sent with no bytes still counts";
	t.grpRecs[1] = 1;
	t.grpBytes[1] = 4;
	t.grpRecs[5] = 2;
	t.grpBytes[5] = 4;
	EXPECT_EQ( 1, ComputeDirtyClassTopGroup( t ) );
	t.grpBytes[5] = 5;
	EXPECT_EQ( 5, ComputeDirtyClassTopGroup( t ) );
}

// [Kaori-Chani] The groups' names run as snap_TallyGroups' masks do.
TEST( SnapshotDirtyClassCensus, GroupsAreNamedInTheTallyOrder )
{
	EXPECT_STREQ( "pos", ComputeDirtyGroupName( 0 ) );
	EXPECT_STREQ( "appear", ComputeDirtyGroupName( 4 ) );
	EXPECT_STREQ( "floorclip", ComputeDirtyGroupName( SNAPDC_GROUPS - 3 ) );
	EXPECT_STREQ( "target", ComputeDirtyGroupName( SNAPDC_GROUPS - 2 ) );
	EXPECT_STREQ( "fade", ComputeDirtyGroupName( SNAPDC_GROUPS - 1 ) );
	EXPECT_STREQ( "?", ComputeDirtyGroupName( -1 ) );
	EXPECT_STREQ( "?", ComputeDirtyGroupName( SNAPDC_GROUPS ) );
}

TEST( SnapshotDirtyClassCensus, ClassesSortByBytesThenId )
{
	SnapDirtyClassTally by[5] = {};
	by[1].records = 1;
	by[1].bytes = 10;
	by[2].records = 2;
	by[2].bytes = 30;
	by[3].records = 1;
	by[3].bytes = 10;
	by[4].records = 1;
	unsigned int out[5] = {};
	unsigned int n = 99;
	ComputeDirtyClassTop( by, 5, out, 5, n );
	ASSERT_EQ( 4u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
	EXPECT_EQ( 3u, out[2] );
	EXPECT_EQ( 4u, out[3] );

	ComputeDirtyClassTop( by, 5, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );

	ComputeDirtyClassTop( by, 5, out, 1, n );
	ASSERT_EQ( 1u, n );
	EXPECT_EQ( 2u, out[0] ) << "a larger class displaces the one in a full list";
}

TEST( SnapshotDirtyClassCensus, NoInputOrRoomNamesNoClass )
{
	SnapDirtyClassTally by[1] = {};
	by[0].records = 1;
	unsigned int out[1] = {};
	unsigned int n = 99;
	ComputeDirtyClassTop( nullptr, 1, out, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeDirtyClassTop( by, 1, nullptr, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeDirtyClassTop( by, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}
