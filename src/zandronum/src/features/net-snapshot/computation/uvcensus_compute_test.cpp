// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: uvcensus_compute_test.cpp
//
// Description: Tests for uvcensus_compute: a write's shape, an actor-tic
// counted once, the counts by source and shape, and the classes' order.
//
//-----------------------------------------------------------------------------

#include "uvcensus_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] An int moves a step by at most 8 and a float by at most 1, either way.
TEST( SnapshotUserVarCensus, AWriteIsSameStepOrJump )
{
	EXPECT_EQ( SNAPUV_SAME, ComputeUserVarShape( false, 5, 5 ) );
	EXPECT_EQ( SNAPUV_STEP, ComputeUserVarShape( false, 5, 13 ) );
	EXPECT_EQ( SNAPUV_STEP, ComputeUserVarShape( false, 13, 5 ) );
	EXPECT_EQ( SNAPUV_JUMP, ComputeUserVarShape( false, 5, 14 ) );
	EXPECT_EQ( SNAPUV_STEP, ComputeUserVarShape( true, 0.5, 1.5 ) );
	EXPECT_EQ( SNAPUV_JUMP, ComputeUserVarShape( true, 1.5, 0.25 ) );
}

// [Kaori-Chani] Several writes in an actor's tic count one actor-tic, and one changed actor-tic
// from the first write that changes the value.
TEST( SnapshotUserVarCensus, AnActorsTicCountsOnce )
{
	SnapUserVarTally t = {};
	unsigned char m = ComputeUserVarNote( 0, SNAPUV_ACTION, SNAPUV_SAME, t );
	EXPECT_EQ( SNAPUV_TIC_WROTE, m );
	EXPECT_EQ( 0u, t.changedTics );
	m = ComputeUserVarNote( m, SNAPUV_BLOCK, SNAPUV_STEP, t );
	m = ComputeUserVarNote( m, SNAPUV_ACS, SNAPUV_JUMP, t );
	EXPECT_EQ( SNAPUV_TIC_WROTE | SNAPUV_TIC_CHANGED, m );
	EXPECT_EQ( 1u, t.wroteTics );
	EXPECT_EQ( 1u, t.changedTics );
	EXPECT_EQ( 1u, t.writes[SNAPUV_ACTION][SNAPUV_SAME] );
	EXPECT_EQ( 1u, t.writes[SNAPUV_BLOCK][SNAPUV_STEP] );
	EXPECT_EQ( 1u, t.writes[SNAPUV_ACS][SNAPUV_JUMP] );
	ComputeUserVarNote( 0, SNAPUV_ACTION, SNAPUV_STEP, t );
	EXPECT_EQ( 2u, t.wroteTics ) << "a new tic";
	EXPECT_EQ( 2u, t.changedTics );
}

TEST( SnapshotUserVarCensus, CountsBySourceAndShape )
{
	SnapUserVarTally t = {};
	t.writes[SNAPUV_ACTION][SNAPUV_SAME] = 1;
	t.writes[SNAPUV_ACTION][SNAPUV_JUMP] = 2;
	t.writes[SNAPUV_ACS][SNAPUV_STEP] = 4;
	t.writes[SNAPUV_BLOCK][SNAPUV_JUMP] = 8;
	EXPECT_EQ( 15u, ComputeUserVarCount( t, -1, -1 ) );
	EXPECT_EQ( 3u, ComputeUserVarCount( t, SNAPUV_ACTION, -1 ) );
	EXPECT_EQ( 10u, ComputeUserVarCount( t, -1, SNAPUV_JUMP ) );
	EXPECT_EQ( 4u, ComputeUserVarCount( t, SNAPUV_ACS, SNAPUV_STEP ) );
	EXPECT_EQ( 0u, ComputeUserVarCount( t, SNAPUV_ACS, SNAPUV_JUMP ) );
}

TEST( SnapshotUserVarCensus, ClassesSortByChangedTicsThenChangesThenId )
{
	SnapUserVarTally by[6] = {};
	by[1].wroteTics = 9;
	by[1].changedTics = 3;
	by[1].writes[SNAPUV_ACTION][SNAPUV_STEP] = 3;
	by[2].wroteTics = 3;
	by[2].changedTics = 3;
	by[2].writes[SNAPUV_ACS][SNAPUV_JUMP] = 5;
	by[3].wroteTics = 4;
	by[4].wroteTics = 1;
	by[5].writes[SNAPUV_BLOCK][SNAPUV_SAME] = 1;
	unsigned int out[6] = {};
	unsigned int n = 99;
	ComputeUserVarTop( by, 6, out, 6, n );
	ASSERT_EQ( 4u, n ) << "class 5 has no actor-tic";
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
	EXPECT_EQ( 3u, out[2] );
	EXPECT_EQ( 4u, out[3] );

	ComputeUserVarTop( by, 6, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
}

TEST( SnapshotUserVarCensus, NoInputOrRoomNamesNoClass )
{
	SnapUserVarTally by[1] = {};
	by[0].wroteTics = 1;
	unsigned int out[1] = {};
	unsigned int n = 99;
	ComputeUserVarTop( nullptr, 1, out, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeUserVarTop( by, 1, nullptr, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeUserVarTop( by, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}
