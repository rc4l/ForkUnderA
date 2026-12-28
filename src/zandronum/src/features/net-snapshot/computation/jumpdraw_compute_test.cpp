// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: jumpdraw_compute_test.cpp
//
// Description: Tests for the synced A_Jump draw's pure helpers.
//
//-----------------------------------------------------------------------------

#include "jumpdraw_compute.h"
#include "trail_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] The same id, tic, call and draw give the same roll on every machine, in 0-255.
TEST( SnapshotJumpDraw, TheSameInputsDrawTheSame )
{
	for ( unsigned int id = 1; id < 40; ++id )
	{
		const unsigned int d = ComputeJumpDraw( id, 1234, 0, 0 );
		EXPECT_EQ( d, ComputeJumpDraw( id, 1234, 0, 0 ) );
		EXPECT_LT( d, 256u );
	}
}

// [Kaori-Chani] Each input moves the roll, and the smoke's stand-in draws apart from it.
TEST( SnapshotJumpDraw, EachInputMovesTheRoll )
{
	unsigned int byId = 0, byTic = 0, byCall = 0, byDraw = 0, bySmoke = 0;
	for ( unsigned int n = 0; n < 64; ++n )
	{
		const unsigned int d = ComputeJumpDraw( 100 + n, 500 + (int)n, 0, 0 );
		byId += ( d != ComputeJumpDraw( 101 + n, 500 + (int)n, 0, 0 ) );
		byTic += ( d != ComputeJumpDraw( 100 + n, 501 + (int)n, 0, 0 ) );
		byCall += ( d != ComputeJumpDraw( 100 + n, 500 + (int)n, 1, 0 ) );
		byDraw += ( d != ComputeJumpDraw( 100 + n, 500 + (int)n, 0, 1 ) );
		bySmoke += ( d != ComputeSmokeJitter( 100 + n, 500 + (int)n, 0 ) );
	}
	EXPECT_GE( byId, 60u );
	EXPECT_GE( byTic, 60u );
	EXPECT_GE( byCall, 60u );
	EXPECT_GE( byDraw, 60u );
	EXPECT_GE( bySmoke, 60u );
}

// [Kaori-Chani] Over many tics the roll is near uniform, so A_Jump(128) jumps about half the time.
TEST( SnapshotJumpDraw, TheRollIsNearUniform )
{
	unsigned int below = 0;
	const unsigned int n = 20000;
	for ( unsigned int t = 0; t < n; ++t )
		below += ( ComputeJumpDraw( 77, (int)t, 0, 0 ) < 128u );
	EXPECT_GT( below, n * 47 / 100 );
	EXPECT_LT( below, n * 53 / 100 );
}

// [Kaori-Chani] Stock's pick: too few parameters stay, a chance draw at or past the chance stays,
// 256 always jumps, and the pick draw chooses among the states.
TEST( SnapshotJumpDraw, ThePickFollowsStock )
{
	EXPECT_EQ( 0, ComputeJumpPick( 1, 256, 0, 0 ) );
	EXPECT_EQ( 0, ComputeJumpPick( 2, 128, 128, 0 ) );
	EXPECT_EQ( 0, ComputeJumpPick( 2, 0, 0, 0 ) );
	EXPECT_EQ( 2, ComputeJumpPick( 2, 128, 127, 9 ) );
	EXPECT_EQ( 2, ComputeJumpPick( 2, 256, 255, 9 ) );
	EXPECT_EQ( 2, ComputeJumpPick( 4, 256, 255, 0 ) );
	EXPECT_EQ( 3, ComputeJumpPick( 4, 256, 255, 1 ) );
	EXPECT_EQ( 4, ComputeJumpPick( 4, 256, 255, 2 ) );
	EXPECT_EQ( 2, ComputeJumpPick( 4, 200, 10, 3 ) );
}

// [Kaori-Chani] Calls count from 0 within a tic, start over on a new one, and stop at 255.
TEST( SnapshotJumpDraw, CallsCountWithinATic )
{
	int tic = -1;
	unsigned char calls = 0;
	EXPECT_EQ( 0u, ComputeJumpCall( tic, calls, 10 ) );
	EXPECT_EQ( 1u, ComputeJumpCall( tic, calls, 10 ) );
	EXPECT_EQ( 2u, ComputeJumpCall( tic, calls, 10 ) );
	EXPECT_EQ( 0u, ComputeJumpCall( tic, calls, 11 ) );
	EXPECT_EQ( 11, tic );
	calls = 255;
	EXPECT_EQ( 255u, ComputeJumpCall( tic, calls, 11 ) );
	EXPECT_EQ( 255u, ComputeJumpCall( tic, calls, 11 ) );
}

// [Doruk-Aksoy] A refused frame takes the numbers the server gave it, so the draw after it has the server's own.
TEST( SnapshotJumpDraw, ARefusedFrameTakesItsCallNumbers )
{
	EXPECT_EQ( 1, ComputeFrameJumpCalls( true, false, 0 ) ) << "an A_Jump of its own";
	EXPECT_EQ( 1, ComputeFrameJumpCalls( false, true, 0 ) ) << "a spawning block";
	EXPECT_EQ( 2, ComputeFrameJumpCalls( false, true, 1 ) ) << "a block and the A_Jump in it";
	EXPECT_EQ( 1, ComputeFrameJumpCalls( false, false, 1 ) ) << "an A_Jump in a block not numbered";
	EXPECT_EQ( 0, ComputeFrameJumpCalls( false, false, 0 ) ) << "any other frame";
	int tic = -1;
	unsigned char calls = 0;
	ComputeSkipJumpCalls( tic, calls, 10, 2 );
	EXPECT_EQ( 2u, ComputeJumpCall( tic, calls, 10 ) );
	ComputeSkipJumpCalls( tic, calls, 11, 0 );
	EXPECT_EQ( 10, tic ) << "none counted leaves the slot";
}

// [Kaori-Chani] A parameter's roll is the same on every machine, inside its range, moved by each
// input, and 0 for no range.
TEST( SnapshotJumpDraw, AParametersRollIsSharedAndInRange )
{
	unsigned int byRoll = 0, byCall = 0, byTic = 0, byId = 0;
	for ( unsigned int n = 0; n < 64; ++n )
	{
		const unsigned int r = ComputeJumpRoll( 7 + n, 300 + (int)n, n, 0, 129 );
		EXPECT_EQ( r, ComputeJumpRoll( 7 + n, 300 + (int)n, n, 0, 129 ) );
		EXPECT_LT( r, 129u );
		byRoll += ( r != ComputeJumpRoll( 7 + n, 300 + (int)n, n, 1, 129 ) );
		byCall += ( r != ComputeJumpRoll( 7 + n, 300 + (int)n, n + 1, 0, 129 ) );
		byTic += ( r != ComputeJumpRoll( 7 + n, 301 + (int)n, n, 0, 129 ) );
		byId += ( r != ComputeJumpRoll( 8 + n, 300 + (int)n, n, 0, 129 ) );
	}
	EXPECT_GT( byRoll, 48u );
	EXPECT_GT( byCall, 48u );
	EXPECT_GT( byTic, 48u );
	EXPECT_GT( byId, 48u );
	EXPECT_EQ( 0u, ComputeJumpRoll( 1, 2, 3, 4, 0 ) );
	EXPECT_EQ( 0u, ComputeJumpRoll( 1, 2, 3, 4, 1 ) );
}

// [Kaori-Chani] A wide range is spread across, as frandom's 2^30 takes it.
TEST( SnapshotJumpDraw, AWideRollReachesItsTopHalf )
{
	unsigned int high = 0;
	for ( unsigned int n = 0; n < 256; ++n )
		high += ( ComputeJumpRoll( 3, 1000, 0, n, 0x40000000u ) >= 0x20000000u );
	EXPECT_GT( high, 96u );
	EXPECT_LT( high, 160u );
}
