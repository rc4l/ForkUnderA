// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: brcensus_compute_test.cpp
//
// Description: Tests for brcensus_compute: a branch's cause, its lateness and
// bucket, and the classes' order.
//
//-----------------------------------------------------------------------------

#include "brcensus_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A random A_Jump names the branch over every other cause, a refire's or a chase's
// over the DoJump it went through, and a branch with none is another's.
TEST( SnapshotBranchCensus, ACauseIsTheFirstItsBitsHold )
{
	EXPECT_EQ( SNAPBRC_AJUMP, ComputeBranchCause( SNAPBRB_AJUMP | SNAPBRB_JUMP | SNAPBRB_CHASE ) );
	EXPECT_EQ( SNAPBRC_REFIRE, ComputeBranchCause( SNAPBRB_JUMP | SNAPBRB_REFIRE ) );
	EXPECT_EQ( SNAPBRC_CHASE, ComputeBranchCause( SNAPBRB_CHASE | SNAPBRB_JUMP ) );
	EXPECT_EQ( SNAPBRC_JUMP, ComputeBranchCause( SNAPBRB_JUMP ) );
	EXPECT_EQ( SNAPBRC_OTHER, ComputeBranchCause( 0 ) );
}

// [Kaori-Chani] The tics to the first record and half the round trip at 35 tics a second.
TEST( SnapshotBranchCensus, LatenessIsTheSendAndHalfThePing )
{
	EXPECT_EQ( 0, ComputeBranchLateTics( 100, 100, 0, 35 ) );
	EXPECT_EQ( 3, ComputeBranchLateTics( 100, 103, 0, 35 ) );
	EXPECT_EQ( 2, ComputeBranchLateTics( 100, 100, 100, 35 ) ) << "1.75 tics rounds to 2";
	EXPECT_EQ( 1, ComputeBranchLateTics( 100, 100, 50, 35 ) ) << "0.875 tics rounds to 1";
	EXPECT_EQ( 4, ComputeBranchLateTics( 100, 98, 200, 35 ) ) << "a send before the branch is 0";
}

TEST( SnapshotBranchCensus, LatenessBuckets )
{
	EXPECT_EQ( 0u, ComputeBranchLateBucket( -1 ) );
	EXPECT_EQ( 0u, ComputeBranchLateBucket( 0 ) );
	EXPECT_EQ( 1u, ComputeBranchLateBucket( 1 ) );
	EXPECT_EQ( 2u, ComputeBranchLateBucket( 2 ) );
	EXPECT_EQ( 3u, ComputeBranchLateBucket( 3 ) );
	EXPECT_EQ( 3u, ComputeBranchLateBucket( 4 ) );
	EXPECT_EQ( 4u, ComputeBranchLateBucket( 5 ) );
	EXPECT_EQ( 4u, ComputeBranchLateBucket( 8 ) );
	EXPECT_EQ( 5u, ComputeBranchLateBucket( 9 ) );
}

// [Kaori-Chani] An arrival lands in its bucket and its cause's sum, an unknown cause as another's.
TEST( SnapshotBranchCensus, AnArrivalIsBucketedAndSummedByCause )
{
	SnapBranchArrival a = {};
	ComputeBranchArrive( a, SNAPBRC_REFIRE, 3 );
	ComputeBranchArrive( a, SNAPBRC_REFIRE, 6 );
	ComputeBranchArrive( a, SNAPBRC_CHASE, -2 );
	ComputeBranchArrive( a, 9, 1 );
	ComputeBranchArrive( a, -1, 0 );
	EXPECT_EQ( 2u, a.late[0] );
	EXPECT_EQ( 1u, a.late[1] );
	EXPECT_EQ( 1u, a.late[3] );
	EXPECT_EQ( 1u, a.late[4] );
	EXPECT_EQ( 9u, a.lateSum[SNAPBRC_REFIRE] );
	EXPECT_EQ( 2u, a.sent[SNAPBRC_REFIRE] );
	EXPECT_EQ( 0u, a.lateSum[SNAPBRC_CHASE] );
	EXPECT_EQ( 1u, a.sent[SNAPBRC_CHASE] );
	EXPECT_EQ( 1u, a.lateSum[SNAPBRC_OTHER] );
	EXPECT_EQ( 2u, a.sent[SNAPBRC_OTHER] );
	EXPECT_EQ( 0u, a.superseded );
}

// [Kaori-Chani] A class's main cause is the one with most, the first of a tie.
TEST( SnapshotBranchCensus, TheMainCauseIsTheLargest )
{
	SnapBranchTally t = {};
	EXPECT_EQ( SNAPBRC_AJUMP, ComputeBranchMainCause( t ) );
	t.byCause[SNAPBRC_CHASE] = 2;
	t.byCause[SNAPBRC_JUMP] = 2;
	EXPECT_EQ( SNAPBRC_CHASE, ComputeBranchMainCause( t ) );
	t.byCause[SNAPBRC_OTHER] = 3;
	EXPECT_EQ( SNAPBRC_OTHER, ComputeBranchMainCause( t ) );
}

TEST( SnapshotBranchCensus, ClassesSortByBranchesThenId )
{
	SnapBranchTally by[5] = {};
	by[1].byCause[SNAPBRC_AJUMP] = 2;
	by[2].byCause[SNAPBRC_REFIRE] = 1;
	by[2].byCause[SNAPBRC_OTHER] = 2;
	by[3].byCause[SNAPBRC_CHASE] = 2;
	by[4].byCause[SNAPBRC_JUMP] = 1;
	EXPECT_EQ( 3u, ComputeBranchTotal( by[2] ) );
	unsigned int out[5] = {};
	unsigned int n = 99;
	ComputeBranchTop( by, 5, out, 5, n );
	ASSERT_EQ( 4u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
	EXPECT_EQ( 3u, out[2] );
	EXPECT_EQ( 4u, out[3] );

	ComputeBranchTop( by, 5, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
}

TEST( SnapshotBranchCensus, NoInputOrRoomNamesNoClass )
{
	SnapBranchTally by[1] = {};
	by[0].byCause[0] = 1;
	unsigned int out[1] = {};
	unsigned int n = 99;
	ComputeBranchTop( nullptr, 1, out, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeBranchTop( by, 1, nullptr, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeBranchTop( by, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}
