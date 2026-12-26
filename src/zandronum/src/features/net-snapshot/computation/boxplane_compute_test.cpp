// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: boxplane_compute_test.cpp
//
// Description: Tests for the box planes' pure helpers: a path's steps, the
// plane a clamp holds a pose to, the reads' cost a frame, and the moved boxes
// a trace's box is matched against.
//
//-----------------------------------------------------------------------------

#include "boxplane_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A raw fixed height from map units.
static int64_t Units( int units )
{
	return (int64_t)units * 65536;
}

// [Kaori-Chani] A box from map units: its left, bottom, right and top.
static void Box( int64_t out[4], int left, int bottom, int right, int top )
{
	out[0] = Units( left );
	out[1] = Units( bottom );
	out[2] = Units( right );
	out[3] = Units( top );
}

// [Kaori-Chani] A step whose floor and ceiling stay level across it.
static SnapStepPlanes Level( int floor, int ceil )
{
	const SnapStepPlanes s = { Units( floor ), Units( floor ), Units( ceil ), Units( ceil ) };
	return s;
}

// [Kaori-Chani] A path takes a step for each tic it starts short of its reach, and none unmoving.
TEST( SnapshotBoxPlanes, AStepForEachTicStartedShortOfTheReach )
{
	EXPECT_EQ( 14u, ComputePlaneSteps( 10.0, 140.0 ) );
	EXPECT_EQ( 15u, ComputePlaneSteps( 10.0, 141.0 ) );
	EXPECT_EQ( 1u, ComputePlaneSteps( 50.0, 0.5 ) );
	EXPECT_EQ( 0u, ComputePlaneSteps( 0.0, 140.0 ) );
	EXPECT_EQ( 0u, ComputePlaneSteps( -1.0, 140.0 ) );
	EXPECT_EQ( 0u, ComputePlaneSteps( 10.0, 0.0 ) );
}

// [Kaori-Chani] With no steps read, or a path that doesn't move, the clamp holds the centre's.
TEST( SnapshotBoxPlanes, NoStepsHoldTheCentres )
{
	const SnapStepPlanes steps[1] = { Level( 16, 128 ) };
	EXPECT_EQ( Units( 3 ), ComputeClampPlane( steps, 0, 10.0, 5.0, false, Units( 3 ) ) );
	EXPECT_EQ( Units( 3 ), ComputeClampPlane( steps, 1, 0.0, 5.0, false, Units( 3 ) ) );
}

// [Kaori-Chani] A step-up under the box but not the centre holds the floor at its height, in the
// step it is in.
TEST( SnapshotBoxPlanes, TheStepThePoseIsInHoldsTheFloor )
{
	const SnapStepPlanes steps[3] = { Level( 0, 256 ), Level( 16, 256 ), Level( 16, 200 ) };
	EXPECT_EQ( Units( 0 ), ComputeClampPlane( steps, 3, 50.0, 0.0, false, Units( 0 ) ) );
	EXPECT_EQ( Units( 0 ), ComputeClampPlane( steps, 3, 50.0, -4.0, false, Units( 0 ) ) );
	EXPECT_EQ( Units( 0 ), ComputeClampPlane( steps, 3, 50.0, 50.0, false, Units( 0 ) ) );
	EXPECT_EQ( Units( 16 ), ComputeClampPlane( steps, 3, 50.0, 50.5, false, Units( 0 ) ) );
	EXPECT_EQ( Units( 256 ), ComputeClampPlane( steps, 3, 50.0, 75.0, true, Units( 256 ) ) );
	EXPECT_EQ( Units( 200 ), ComputeClampPlane( steps, 3, 50.0, 125.0, true, Units( 256 ) ) );
}

// [Kaori-Chani] Past the last step read, the last step's end holds the pose.
TEST( SnapshotBoxPlanes, PastTheLastStepItsEndHolds )
{
	SnapStepPlanes steps[2] = { Level( 0, 256 ), Level( 0, 256 ) };
	steps[1].floorTo = Units( 8 );
	EXPECT_EQ( Units( 8 ), ComputeClampPlane( steps, 2, 50.0, 400.0, false, Units( 0 ) ) );
}

// [Kaori-Chani] On a slope the box's plane lies on, a pose inside a step reads between its ends.
TEST( SnapshotBoxPlanes, ASlopeReadsBetweenTheStepsEnds )
{
	SnapStepPlanes steps[1] = { Level( 0, 0 ) };
	steps[0].floorFrom = Units( 10 );
	steps[0].floorTo = Units( 20 );
	steps[0].ceilFrom = Units( 120 );
	steps[0].ceilTo = Units( 100 );
	EXPECT_EQ( Units( 15 ), ComputeClampPlane( steps, 1, 40.0, 20.0, false, Units( 0 ) ) );
	EXPECT_EQ( Units( 110 ), ComputeClampPlane( steps, 1, 40.0, 20.0, true, Units( 256 ) ) );
}

// [Kaori-Chani] The centre's plane holds where above the box's floor or below its ceiling, as a
// plane that moved since the record was read.
TEST( SnapshotBoxPlanes, TheCentresHoldsPastTheBoxs )
{
	const SnapStepPlanes steps[1] = { Level( 16, 128 ) };
	EXPECT_EQ( Units( 24 ), ComputeClampPlane( steps, 1, 10.0, 5.0, false, Units( 24 ) ) );
	EXPECT_EQ( Units( 96 ), ComputeClampPlane( steps, 1, 10.0, 5.0, true, Units( 96 ) ) );
	EXPECT_EQ( Units( 128 ), ComputeClampPlane( steps, 1, 10.0, 5.0, true, Units( 256 ) ) );
}

// [Kaori-Chani] A line stops the step it lies in and those after it, and one it lies less than a
// unit past, and none without a line.
TEST( SnapshotBoxPlanes, ALineStopsItsStepAndThoseAfter )
{
	EXPECT_TRUE( ComputeLineStopsStep( 0.0, 20.0, 1 ) );
	EXPECT_TRUE( ComputeLineStopsStep( 15.0, 20.0, 1 ) );
	EXPECT_TRUE( ComputeLineStopsStep( 21.0, 20.0, 1 ) );
	EXPECT_FALSE( ComputeLineStopsStep( 21.5, 20.0, 1 ) );
	EXPECT_TRUE( ComputeLineStopsStep( 21.5, 20.0, 2 ) );
	EXPECT_TRUE( ComputeLineStopsStep( 15.0, 20.0, 2 ) );
	EXPECT_FALSE( ComputeLineStopsStep( -1.0, 20.0, 1 ) );
}

// [Kaori-Chani] A frame's reads add to the window's, the worst frame kept, and the next one starts
// from none.
TEST( SnapshotBoxPlanes, AFramesReadsAddAndTheWorstIsKept )
{
	SnapPlaneReadCost c = {};
	c.now = 14;
	ComputePlaneReadFrame( c );
	EXPECT_EQ( 0u, c.now );
	c.now = 3;
	ComputePlaneReadFrame( c );
	ComputePlaneReadFrame( c );
	EXPECT_EQ( 17u, c.reads );
	EXPECT_EQ( 3u, c.frames );
	EXPECT_EQ( 14u, c.worst );
	EXPECT_EQ( 0u, c.now );
}

// [Kaori-Chani] A value moves only when it differs from the one kept, which it then becomes.
TEST( SnapshotBoxPlanes, AKeptValueMovesOnlyWhenItChanges )
{
	int64_t kept = Units( 0 );
	EXPECT_FALSE( ComputeKeptMoved( kept, Units( 0 ) ) );
	EXPECT_TRUE( ComputeKeptMoved( kept, Units( 64 ) ) );
	EXPECT_EQ( Units( 64 ), kept );
	EXPECT_FALSE( ComputeKeptMoved( kept, Units( 64 ) ) );
}

// [Kaori-Chani] A moved box is kept until eight are, then merged into the one it grows least; an
// empty one, or any on a tic the whole map moved, adds nothing.
TEST( SnapshotBoxPlanes, AMovedBoxIsKeptThenMergedWhereItGrowsLeast )
{
	SnapMovedBoxes m = {};
	int64_t b[4];
	Box( b, 10, 0, 0, 10 );
	ComputeMovedBoxAdd( m, b );
	Box( b, 0, 10, 10, 0 );
	ComputeMovedBoxAdd( m, b );
	EXPECT_EQ( 0u, m.count ) << "empty boxes";
	for ( int k = 0; k < SNAP_MOVED_BOXES; ++k )
	{
		Box( b, 1000 * k, 0, 1000 * k + 64, 64 );
		ComputeMovedBoxAdd( m, b );
	}
	EXPECT_EQ( (unsigned int)SNAP_MOVED_BOXES, m.count );
	Box( b, 3100, 0, 3164, 64 );
	ComputeMovedBoxAdd( m, b );
	EXPECT_EQ( (unsigned int)SNAP_MOVED_BOXES, m.count );
	EXPECT_EQ( Units( 3000 ), m.box[3][0] );
	EXPECT_EQ( Units( 3164 ), m.box[3][2] );
	EXPECT_EQ( Units( 64 ), m.box[3][3] );
	EXPECT_EQ( Units( 2064 ), m.box[2][2] ) << "the others kept";
	EXPECT_EQ( Units( 4000 ), m.box[4][0] );
	m.bWhole = true;
	m.count = 0;
	ComputeMovedBoxAdd( m, b );
	EXPECT_EQ( 0u, m.count ) << "the whole map";
}

// [Kaori-Chani] A plane-move tic since the trace's meets it where a moved box touches its box,
// edges included, moved the whole map, or is older than the tics kept; none otherwise.
TEST( SnapshotBoxPlanes, AMoveMeetsATraceOnlyWhereItsBoxTouches )
{
	SnapMovedBoxes gens[SNAP_MOVED_GENS] = {};
	int64_t moved[4], trace[4], empty[4];
	Box( trace, 0, 0, 100, 100 );
	EXPECT_FALSE( ComputeMovesMeet( gens, 5, 5, trace ) ) << "no move since";
	EXPECT_TRUE( ComputeMovesMeet( gens, 5, 5 + SNAP_MOVED_GENS + 1, trace ) ) << "older";
	EXPECT_FALSE( ComputeMovesMeet( gens, 5, 7, trace ) ) << "no boxes";
	SnapMovedBoxes & seventh = gens[7 % SNAP_MOVED_GENS];
	Box( moved, 101, 0, 200, 100 );
	ComputeMovedBoxAdd( seventh, moved );
	Box( moved, -200, 0, -1, 100 );
	ComputeMovedBoxAdd( seventh, moved );
	Box( moved, 0, 101, 100, 200 );
	ComputeMovedBoxAdd( seventh, moved );
	Box( moved, 0, -200, 100, -1 );
	ComputeMovedBoxAdd( seventh, moved );
	EXPECT_FALSE( ComputeMovesMeet( gens, 5, 7, trace ) ) << "off it on every side";
	Box( moved, 100, 100, 150, 150 );
	ComputeMovedBoxAdd( gens[6 % SNAP_MOVED_GENS], moved );
	EXPECT_TRUE( ComputeMovesMeet( gens, 5, 7, trace ) ) << "a corner touching";
	EXPECT_FALSE( ComputeMovesMeet( gens, 6, 7, trace ) ) << "a tic the trace saw";
	Box( empty, 10, 0, 0, 10 );
	EXPECT_FALSE( ComputeMovesMeet( gens, 5, 7, empty ) ) << "an empty box";
	gens[8 % SNAP_MOVED_GENS].bWhole = true;
	EXPECT_TRUE( ComputeMovesMeet( gens, 7, 8, trace ) ) << "the whole map";
}
