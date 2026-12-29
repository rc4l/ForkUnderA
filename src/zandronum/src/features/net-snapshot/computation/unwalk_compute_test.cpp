// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: unwalk_compute_test.cpp
//
// Description: Tests for the unwalkable census's pure helpers.
//
//-----------------------------------------------------------------------------

#include "unwalk_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A held, capped or ended walk is named so whatever it crossed, as a synced draw
// would not land it.
TEST( SnapshotUnwalkCensus, AStoppedWalkIsNamedOverWhatItCrossed )
{
	EXPECT_EQ( SNAPUW_HELD, ComputeUnwalkWalkReason( true, true, true, true, true ) );
	EXPECT_EQ( SNAPUW_HELD, ComputeUnwalkWalkReason( false, true, false, true, false ) );
	EXPECT_EQ( SNAPUW_CAPPED, ComputeUnwalkWalkReason( true, true, true, false, true ) );
	EXPECT_EQ( SNAPUW_END, ComputeUnwalkWalkReason( false, true, true, false, false ) );
}

// [Doruk-Aksoy] A walk that crossed a fraction of a tic is sub-tic, unless it stopped, which it names first.
TEST( SnapshotUnwalkCensus, AFractionalWalkIsSubTicUnlessItStopped )
{
	EXPECT_EQ( SNAPUW_SUBTIC, ComputeUnwalkSubTicReason( SNAPUW_NONE, true ) );
	EXPECT_EQ( SNAPUW_SUBTIC, ComputeUnwalkSubTicReason( SNAPUW_RNG, true ) );
	EXPECT_EQ( SNAPUW_HELD, ComputeUnwalkSubTicReason( SNAPUW_HELD, true ) );
	EXPECT_EQ( SNAPUW_CAPPED, ComputeUnwalkSubTicReason( SNAPUW_CAPPED, true ) );
	EXPECT_EQ( SNAPUW_END, ComputeUnwalkSubTicReason( SNAPUW_END, true ) );
	EXPECT_EQ( SNAPUW_NONE, ComputeUnwalkSubTicReason( SNAPUW_NONE, false ) );
	EXPECT_STREQ( "sub-tic", ComputeUnwalkReasonName( SNAPUW_SUBTIC ) );
}

// [Kaori-Chani] A landed walk is random alone, random and Fast/Slow, Fast/Slow, or clean.
TEST( SnapshotUnwalkCensus, ALandedWalkIsRandomScaledOrClean )
{
	EXPECT_EQ( SNAPUW_RNG, ComputeUnwalkWalkReason( true, true, false, false, false ) );
	EXPECT_EQ( SNAPUW_RNGSCALED, ComputeUnwalkWalkReason( true, true, true, false, false ) );
	EXPECT_EQ( SNAPUW_SCALED, ComputeUnwalkWalkReason( true, false, true, false, false ) );
	EXPECT_EQ( SNAPUW_NONE, ComputeUnwalkWalkReason( true, false, false, false, false ) );
}

// [Kaori-Chani] The names run as the reasons do.
TEST( SnapshotUnwalkCensus, ReasonsAreNamedInOrder )
{
	EXPECT_STREQ( "unknown state", ComputeUnwalkReasonName( SNAPUW_STATE ) );
	EXPECT_STREQ( "random", ComputeUnwalkReasonName( SNAPUW_RNG ) );
	EXPECT_STREQ( "diverged", ComputeUnwalkReasonName( SNAPUW_DIVERGED ) );
	EXPECT_STREQ( "?", ComputeUnwalkReasonName( SNAPUW_NONE ) );
	EXPECT_STREQ( "?", ComputeUnwalkReasonName( SNAPUW_REASONS ) );
}

// [Kaori-Chani] Every decision counts, a reason only when it names one.
TEST( SnapshotUnwalkCensus, ADecisionCountsWithItsReason )
{
	SnapUnwalkTally t = {};
	ComputeUnwalkNote( t, SNAPUW_NONE );
	ComputeUnwalkNote( t, SNAPUW_RNG );
	ComputeUnwalkNote( t, SNAPUW_RNG );
	ComputeUnwalkNote( t, SNAPUW_DIVERGED );
	ComputeUnwalkNote( t, SNAPUW_REASONS );
	EXPECT_EQ( 5u, t.decisions );
	EXPECT_EQ( 2u, t.byReason[SNAPUW_RNG] );
	EXPECT_EQ( 1u, t.byReason[SNAPUW_DIVERGED] );
	EXPECT_EQ( 3u, ComputeUnwalkCount( t ) );
}

TEST( SnapshotUnwalkCensus, ClassesSortByUnderivableThenId )
{
	SnapUnwalkTally by[5] = {};
	by[1].byReason[SNAPUW_RNG] = 2;
	by[2].byReason[SNAPUW_STATE] = 1;
	by[2].byReason[SNAPUW_HELD] = 2;
	by[3].byReason[SNAPUW_PHASE] = 2;
	by[4].decisions = 9;
	unsigned int out[5] = {};
	unsigned int n = 99;
	ComputeUnwalkTop( by, 5, out, 5, n );
	ASSERT_EQ( 3u, n ) << "class 4 decided only derivably";
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
	EXPECT_EQ( 3u, out[2] ) << "a tie with class 1 goes to the lower id";

	ComputeUnwalkTop( by, 5, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );

	ComputeUnwalkTop( by, 5, out, 1, n );
	ASSERT_EQ( 1u, n );
	EXPECT_EQ( 2u, out[0] ) << "a larger class displaces the one in a full list";
}

TEST( SnapshotUnwalkCensus, NoInputOrRoomNamesNoClass )
{
	SnapUnwalkTally by[1] = {};
	by[0].byReason[0] = 1;
	unsigned int out[1] = {};
	unsigned int n = 99;
	ComputeUnwalkTop( nullptr, 1, out, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeUnwalkTop( by, 1, nullptr, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeUnwalkTop( by, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}
