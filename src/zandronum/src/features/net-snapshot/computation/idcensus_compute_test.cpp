// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: idcensus_compute_test.cpp
//
// Description: Tests for idcensus_compute: an id asked before or after its
// capture, a joiner's ask, the window's end, and the classes' order.
//
//-----------------------------------------------------------------------------

#include "idcensus_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A spawn sender asks at the spawn, before the tic's capture: legacy sent it.
TEST( SnapshotIdCensus, AnIdAskedThenCapturedIsSent )
{
	SnapIdTally t = {};
	unsigned char f = ComputeIdAsked( 0, true, false, t );
	f = ComputeIdCaptured( f, t );
	EXPECT_EQ( 1u, t.captured );
	EXPECT_EQ( 1u, t.asked );
	EXPECT_EQ( 1u, t.suppressed );
	EXPECT_EQ( 0u, t.never );
	EXPECT_EQ( SNAPIDC_ASKED | SNAPIDC_CAPTURED | SNAPIDC_CAPWIN, f );
}

// [Kaori-Chani] An id captured with no ask is never sent, until a later ask in the same window.
TEST( SnapshotIdCensus, ACapturedIdIsNeverUntilAsked )
{
	SnapIdTally t = {};
	unsigned char f = ComputeIdCaptured( 0, t );
	EXPECT_EQ( 1u, t.never );
	f = ComputeIdCaptured( f, t );
	EXPECT_EQ( 1u, t.captured ) << "once a life";
	f = ComputeIdAsked( f, false, false, t );
	EXPECT_EQ( 0u, t.never );
	EXPECT_EQ( 1u, t.asked );
	EXPECT_EQ( 0u, t.suppressed );
	f = ComputeIdAsked( f, true, false, t );
	EXPECT_EQ( 1u, t.asked ) << "once a life";
	EXPECT_EQ( 0u, t.suppressed );
}

// [Kaori-Chani] A joiner's ask counts the joiner once, and is an ask if none came before.
TEST( SnapshotIdCensus, AJoinersAskCountsOnce )
{
	SnapIdTally t = {};
	unsigned char f = ComputeIdCaptured( 0, t );
	f = ComputeIdAsked( f, true, true, t );
	f = ComputeIdAsked( f, true, true, t );
	EXPECT_EQ( 1u, t.joiner );
	EXPECT_EQ( 1u, t.asked );
	EXPECT_EQ( 0u, t.never );
	EXPECT_NE( 0, f & SNAPIDC_JOINER );
}

// [Kaori-Chani] Past the window an earlier capture is not in the new window's never, so a later ask
// leaves it alone.
TEST( SnapshotIdCensus, AnAskPastTheWindowLeavesNeverAlone )
{
	SnapIdTally t = {};
	unsigned char f = ComputeIdCaptured( 0, t );
	f = ComputeIdWindowEnd( f );
	EXPECT_EQ( SNAPIDC_CAPTURED, f );
	SnapIdTally next = {};
	f = ComputeIdAsked( f, false, false, next );
	EXPECT_EQ( 0u, next.never );
	EXPECT_EQ( 1u, next.asked );
	f = ComputeIdCaptured( f, next );
	EXPECT_EQ( 0u, next.captured ) << "captured in the window before";
}

TEST( SnapshotIdCensus, ClassesSortByNeverThenCapturedThenId )
{
	SnapIdTally by[6] = {};
	by[1].captured = 5;
	by[1].never = 2;
	by[2].captured = 9;
	by[2].never = 2;
	by[3].captured = 4;
	by[4].asked = 1;
	by[5].captured = 4;
	unsigned int out[6] = {};
	unsigned int n = 99;
	ComputeIdCensusTop( by, 6, out, 6, n );
	ASSERT_EQ( 5u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
	EXPECT_EQ( 3u, out[2] );
	EXPECT_EQ( 5u, out[3] );
	EXPECT_EQ( 4u, out[4] );

	ComputeIdCensusTop( by, 6, out, 2, n );
	ASSERT_EQ( 2u, n );
	EXPECT_EQ( 2u, out[0] );
	EXPECT_EQ( 1u, out[1] );
}

TEST( SnapshotIdCensus, NoInputOrRoomNamesNoClass )
{
	SnapIdTally by[1] = {};
	by[0].captured = 1;
	unsigned int out[1] = {};
	unsigned int n = 99;
	ComputeIdCensusTop( nullptr, 1, out, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeIdCensusTop( by, 1, nullptr, 1, n );
	EXPECT_EQ( 0u, n );
	n = 99;
	ComputeIdCensusTop( by, 1, out, 0, n );
	EXPECT_EQ( 0u, n );
}
