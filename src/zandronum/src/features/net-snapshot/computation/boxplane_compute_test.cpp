// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: boxplane_compute_test.cpp
//
// Description: Tests for the box planes' pure helpers: a path's steps, the
// plane a clamp holds a pose to, and the reads' cost a frame.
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
