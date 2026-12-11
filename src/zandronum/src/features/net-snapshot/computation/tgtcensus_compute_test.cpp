// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: tgtcensus_compute_test.cpp
//
// Description: Tests for tgtcensus_compute: a monster's target change, its
// tally, a CLIENTSIDE script's read, and the classes' order.
//
//-----------------------------------------------------------------------------

#include "tgtcensus_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

TEST( SnapshotTargetCensus, ATargetChangeFromBeforeAndNow )
{
	EXPECT_EQ( SNAPTGT_FIRST, ComputeTargetChange( false, true, true, false ) );
	EXPECT_EQ( SNAPTGT_SAME, ComputeTargetChange( true, true, true, true ) );
	EXPECT_EQ( SNAPTGT_SWITCHED, ComputeTargetChange( true, true, true, false ) );
	EXPECT_EQ( SNAPTGT_LOST, ComputeTargetChange( true, true, false, false ) );
	EXPECT_EQ( SNAPTGT_ACQUIRED, ComputeTargetChange( true, false, true, false ) );
	EXPECT_EQ( SNAPTGT_SAME, ComputeTargetChange( true, false, false, true ) ) << "none both";
}

TEST( SnapshotTargetCensus, AMonstersCaptureTallies )
{
	SnapTargetTally t = {};
	ComputeTargetNote( t, SNAPTGT_FIRST, false );
	ComputeTargetNote( t, SNAPTGT_ACQUIRED, true );
	ComputeTargetNote( t, SNAPTGT_SWITCHED, true );
	ComputeTargetNote( t, SNAPTGT_SAME, true );
	ComputeTargetNote( t, SNAPTGT_LOST, false );
	EXPECT_EQ( 5u, t.tics );
	EXPECT_EQ( 3u, t.hunting );
	EXPECT_EQ( 1u, t.acquired );
	EXPECT_EQ( 1u, t.switched );
	EXPECT_EQ( 1u, t.lost );
}

// [Kaori-Chani] A read with no target counts as none, and as none on a mirror when it was one.
TEST( SnapshotTargetCensus, AScriptsReadTallies )
{
	SnapScriptTargetTally t = {};
	ComputeScriptTargetNote( t, SNAPTGR_SETACTIVATOR, true, false );
	ComputeScriptTargetNote( t, SNAPTGR_POINTER, false, false );
	ComputeScriptTargetNote( t, SNAPTGR_TARGETTID, true, true );
	ComputeScriptTargetNote( t, SNAPTGR_POINTEREQUAL, false, true );
	EXPECT_EQ( 4u, ComputeScriptTargetReads( t ) );
	EXPECT_EQ( 1u, t.reads[SNAPTGR_SETACTIVATOR] );
	EXPECT_EQ( 2u, t.onMirror );
	EXPECT_EQ( 2u, t.none );
	EXPECT_EQ( 1u, t.noneOnMirror );
}

TEST( SnapshotTargetCensus, MonsterClassesSortBySwitchesThenChangesThenId )
{
	SnapTargetTally by[7] = {};
	by[1].tics = 9;
	by[1].switched = 2;
	by[2].tics = 3;
	by[2].switched = 2;
	by[2].acquired = 1;
	by[3].tics = 4;
	by[3].lost = 1;
	by[4].tics = 1;
	by[5].hunting = 1;
	by[6].tics = 2;
	unsigned int out[7] = {};
	unsigned int n = 99;
	ComputeTargetTop( by, 7, out, 7, n );
	ASSERT_EQ( 5u, n ) << "class 5 has no actor-tic";
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
	EXPECT_EQ( 3u, out[2] );
	EXPECT_EQ( 4u, out[3] );
	EXPECT_EQ( 6u, out[4] ) << "a tie with class 4 goes to the lower id";

	ComputeTargetTop( by, 7, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
}

TEST( SnapshotTargetCensus, ScriptClassesSortByReadsThenId )
{
	SnapScriptTargetTally by[4] = {};
	by[1].reads[SNAPTGR_POINTER] = 2;
	by[2].reads[SNAPTGR_SETACTIVATOR] = 3;
	by[3].reads[SNAPTGR_TARGETTID] = 2;
	by[0].none = 1;
	unsigned int out[4] = {};
	unsigned int n = 99;
	ComputeScriptTargetTop( by, 4, out, 4, n );
	ASSERT_EQ( 3u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
	EXPECT_EQ( 3u, out[2] );

	ComputeScriptTargetTop( by, 4, out, 1, n );
	ASSERT_EQ( 1u, n ) << "a full list drops what sorts after it";
	EXPECT_EQ( 2u, out[0] );
}

TEST( SnapshotTargetCensus, NoInputOrRoomNamesNoClass )
{
	SnapTargetTally by[1] = {};
	by[0].tics = 1;
	SnapScriptTargetTally sby[1] = {};
	sby[0].reads[0] = 1;
	unsigned int out[1] = {};
	unsigned int n = 99;
	ComputeTargetTop( nullptr, 1, out, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeTargetTop( by, 1, nullptr, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeTargetTop( by, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeScriptTargetTop( nullptr, 1, out, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeScriptTargetTop( sby, 1, nullptr, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeScriptTargetTop( sby, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}
