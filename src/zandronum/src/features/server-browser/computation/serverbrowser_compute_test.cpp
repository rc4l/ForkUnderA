// [rc4l] Tests for the server browser's presentation logic. Every line/branch (the coverage gate
// enforces 100% on *_compute.cpp).
//
// The cases that matter most are the ones the old browser got wrong: telling "still looking" apart
// from "nothing there", and keeping the list still while results arrive underneath the cursor.
//
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "features/server-browser/computation/serverbrowser_compute.h"

#include <gtest/gtest.h>

using zx::BrowserCounts;
using zx::BrowserPhase;
using zx::ComputeBrowserPhase;
using zx::ComputeClampedSelection;
using zx::ComputeServerFull;
using zx::ComputeRestoredScroll;
using zx::ComputeOtherTabText;
using zx::ComputePingBucket;
using zx::ComputeRowWindow;
using zx::ComputeServerCountText;
using zx::ComputeSpinnerFrame;
using zx::PingBucket;
using zx::RowWindow;

namespace
{
BrowserCounts Counts( int waiting, int active, int timedOut, int bad )
{
	BrowserCounts c;
	c.waiting = waiting;
	c.active = active;
	c.timedOut = timedOut;
	c.badResponse = bad;
	return c;
}
}

// ---- BrowserPhase: the distinction the old browser could not make ----------

TEST( BrowserPhase, NothingKnownYetIsLoadingNotEmpty )
{
	// Registry not yet answered: we do not know whether any server exists.
	EXPECT_EQ( ComputeBrowserPhase( true, Counts( 0, 0, 0, 0 )), BrowserPhase::Loading );
	// Registry answered, servers asked, none replied yet.
	EXPECT_EQ( ComputeBrowserPhase( false, Counts( 5, 0, 0, 0 )), BrowserPhase::Loading );
}

TEST( BrowserPhase, GenuinelyEmptyOnlyWhenNothingIsOutstanding )
{
	// The registry answered with no servers at all.
	EXPECT_EQ( ComputeBrowserPhase( false, Counts( 0, 0, 0, 0 )), BrowserPhase::Empty );

	// Every server we knew about failed. Still Empty -- those failures are the REASON the list is
	// empty, not a reason to keep spinning forever.
	EXPECT_EQ( ComputeBrowserPhase( false, Counts( 0, 0, 3, 0 )), BrowserPhase::Empty );
	EXPECT_EQ( ComputeBrowserPhase( false, Counts( 0, 0, 0, 2 )), BrowserPhase::Empty );
	EXPECT_EQ( ComputeBrowserPhase( false, Counts( 0, 0, 1, 1 )), BrowserPhase::Empty );
}

TEST( BrowserPhase, AnythingDrawableBeatsWaiting )
{
	// One server answered while nine are outstanding: show the one, do not hide it behind a spinner.
	EXPECT_EQ( ComputeBrowserPhase( false, Counts( 9, 1, 0, 0 )), BrowserPhase::Ready );
	// Even mid-registry-refresh, existing results stay on screen.
	EXPECT_EQ( ComputeBrowserPhase( true, Counts( 0, 4, 0, 0 )), BrowserPhase::Ready );
	EXPECT_EQ( ComputeBrowserPhase( false, Counts( 0, 2, 5, 3 )), BrowserPhase::Ready );
}

// ---- Spinner ---------------------------------------------------------------

TEST( SpinnerFrame, AdvancesAndWraps )
{
	EXPECT_EQ( ComputeSpinnerFrame( 0, 4, 3 ), 0 );
	EXPECT_EQ( ComputeSpinnerFrame( 2, 4, 3 ), 0 );  // same frame until ticsPerFrame elapses
	EXPECT_EQ( ComputeSpinnerFrame( 3, 4, 3 ), 1 );
	EXPECT_EQ( ComputeSpinnerFrame( 11, 4, 3 ), 3 );
	EXPECT_EQ( ComputeSpinnerFrame( 12, 4, 3 ), 0 ); // wraps
}

TEST( SpinnerFrame, RefusesToCrashOnNonsense )
{
	EXPECT_EQ( ComputeSpinnerFrame( 10, 0, 3 ), 0 );   // no frames: would divide by zero
	EXPECT_EQ( ComputeSpinnerFrame( 10, -1, 3 ), 0 );
	EXPECT_EQ( ComputeSpinnerFrame( 10, 4, 0 ), 0 );
	EXPECT_EQ( ComputeSpinnerFrame( 10, 4, -2 ), 0 );
	EXPECT_EQ( ComputeSpinnerFrame( -5, 4, 3 ), 0 );   // negative tic must not index backwards
}

// ---- Ping buckets ----------------------------------------------------------

TEST( PingBucket, BoundariesAreExact )
{
	EXPECT_EQ( ComputePingBucket( -1 ), PingBucket::Unknown );
	EXPECT_EQ( ComputePingBucket( 0 ), PingBucket::Good );
	EXPECT_EQ( ComputePingBucket( 79 ), PingBucket::Good );
	EXPECT_EQ( ComputePingBucket( 80 ), PingBucket::Fair );
	EXPECT_EQ( ComputePingBucket( 159 ), PingBucket::Fair );
	EXPECT_EQ( ComputePingBucket( 160 ), PingBucket::Poor );
	EXPECT_EQ( ComputePingBucket( 9999 ), PingBucket::Poor );
}

// ---- Row window ------------------------------------------------------------

TEST( RowWindow, ShortListShowsEverythingFromTheTop )
{
	const RowWindow w = ComputeRowWindow( 3, 10, 0, 0 );
	EXPECT_EQ( w.first, 0 );
	EXPECT_EQ( w.count, 3 ); // count is the rows that EXIST, not the page size
}

TEST( RowWindow, EmptyOrDegenerateInputDrawsNothing )
{
	EXPECT_EQ( ComputeRowWindow( 0, 10, -1, 0 ).count, 0 );
	EXPECT_EQ( ComputeRowWindow( -5, 10, 0, 0 ).count, 0 );
	EXPECT_EQ( ComputeRowWindow( 10, 0, 0, 0 ).count, 0 );
	EXPECT_EQ( ComputeRowWindow( 10, -1, 0, 0 ).count, 0 );
}

TEST( RowWindow, ScrollsOnlyAsFarAsNeededToRevealTheSelection )
{
	// Selection below the window: scroll down by exactly one row, not a whole page and not a recentre.
	RowWindow w = ComputeRowWindow( 50, 8, 8, 0 );
	EXPECT_EQ( w.first, 1 );
	EXPECT_EQ( w.count, 8 );

	// Selection above the window: scroll up to sit on it.
	w = ComputeRowWindow( 50, 8, 4, 10 );
	EXPECT_EQ( w.first, 4 );

	// Selection already visible: the window does not move at all. This is what keeps the list still
	// while servers stream in.
	w = ComputeRowWindow( 50, 8, 12, 10 );
	EXPECT_EQ( w.first, 10 );
}

TEST( RowWindow, RecoversWhenTheListShrinksUnderneath )
{
	// Scrolled to row 40 of 50, then the list collapses to 12 entries.
	const RowWindow w = ComputeRowWindow( 12, 8, -1, 40 );
	EXPECT_EQ( w.first, 4 );  // pinned to the last full page
	EXPECT_EQ( w.count, 8 );
}

TEST( RowWindow, IgnoresAnOutOfRangeOrAbsentSelection )
{
	// No selection: the window is left where it was.
	EXPECT_EQ( ComputeRowWindow( 50, 8, -1, 6 ).first, 6 );
	// Selection past the end (list shrank but the caller has not clamped yet): must not scroll to it.
	EXPECT_EQ( ComputeRowWindow( 50, 8, 999, 6 ).first, 6 );
	// Negative currentFirst is clamped rather than producing a negative index.
	EXPECT_EQ( ComputeRowWindow( 50, 8, -1, -3 ).first, 0 );
}

TEST( RowWindow, LastPageIsPartialNotOverrun )
{
	const RowWindow w = ComputeRowWindow( 10, 4, 9, 7 );
	EXPECT_EQ( w.first, 6 );
	EXPECT_EQ( w.count, 4 );
	EXPECT_LE( w.first + w.count, 10 ); // never reads past the end
}

// ---- Selection clamping ----------------------------------------------------

TEST( ClampedSelection, TracksAListChangingUnderIt )
{
	EXPECT_EQ( ComputeClampedSelection( 3, 10 ), 3 );   // unchanged when valid
	EXPECT_EQ( ComputeClampedSelection( 20, 10 ), 9 );  // list shrank -> last row
	EXPECT_EQ( ComputeClampedSelection( -1, 10 ), 0 );  // first result arrives -> select it
	EXPECT_EQ( ComputeClampedSelection( 5, 0 ), -1 );   // list emptied -> nothing selected
	EXPECT_EQ( ComputeClampedSelection( -1, 0 ), -1 );
	EXPECT_EQ( ComputeClampedSelection( 0, -2 ), -1 );  // nonsense total
}

// ---- Server count text -----------------------------------------------------

TEST( ServerCountText, OnlyOneServerIsSingular )
{
	EXPECT_EQ( ComputeServerCountText( 0, 0, false ), "0 servers" );
	EXPECT_EQ( ComputeServerCountText( 1, 1, false ), "1 server" );
	EXPECT_EQ( ComputeServerCountText( 2, 2, false ), "2 servers" );
	EXPECT_EQ( ComputeServerCountText( 11, 11, false ), "11 servers" );
}

TEST( ServerCountText, AFilteredCountAgreesWithTheTotal )
{
	EXPECT_EQ( ComputeServerCountText( 1, 1, true ), "1 of 1 server" );
	EXPECT_EQ( ComputeServerCountText( 1, 5, true ), "1 of 5 servers" );
	EXPECT_EQ( ComputeServerCountText( 2, 5, true ), "2 of 5 servers" );
}

TEST( ServerCountText, AnUnfilteredCountIgnoresTheTotal )
{
	EXPECT_EQ( ComputeServerCountText( 1, 5, false ), "1 server" );
}

TEST( OtherTabText, NamesTheTabThatListsThem )
{
	EXPECT_EQ( ComputeOtherTabText( 1, "PRIVATE" ), "1 listed under PRIVATE" );
	EXPECT_EQ( ComputeOtherTabText( 12, "PUBLIC" ), "12 listed under PUBLIC" );
}

// ---------------------------------------------------------- restoring a scroll position

TEST( RestoredScroll, KeepsAPositionThatStillFits )
{
	EXPECT_EQ( ComputeRestoredScroll( 12, 60, 14 ), 12 );
	EXPECT_EQ( ComputeRestoredScroll( 0, 60, 14 ), 0 );
}

TEST( RestoredScroll, PinsToTheLastFullPageWhenTheListShrank )
{
	// The case that matters: 60 servers, scrolled deep, and most of them time out before we look
	// again. Row 40 is nowhere -- and because the first row is fed back into hit-testing, leaving it
	// there aims clicks at rows that no longer exist.
	EXPECT_EQ( ComputeRestoredScroll( 40, 20, 14 ), 6 );
	EXPECT_EQ( ComputeRestoredScroll( 40, 15, 14 ), 1 );
}

TEST( RestoredScroll, GoesToTheTopWhenEverythingFitsOnScreen )
{
	// Which is also the moment the scrollbar disappears: there is no track left to be positioned on,
	// so the only position that can be right is the top.
	EXPECT_EQ( ComputeRestoredScroll( 40, 14, 14 ), 0 );
	EXPECT_EQ( ComputeRestoredScroll( 40, 3, 14 ), 0 );
	EXPECT_EQ( ComputeRestoredScroll( 1, 2, 14 ), 0 );
}

TEST( RestoredScroll, GoesToTheTopWhenEveryServerDied )
{
	EXPECT_EQ( ComputeRestoredScroll( 40, 0, 14 ), 0 );
	EXPECT_EQ( ComputeRestoredScroll( 0, 0, 14 ), 0 );
}

TEST( RestoredScroll, SurvivesNonsenseInput )
{
	EXPECT_EQ( ComputeRestoredScroll( -5, 60, 14 ), 0 );	// never above the first row
	EXPECT_EQ( ComputeRestoredScroll( 12, -3, 14 ), 0 );	// negative total
	EXPECT_EQ( ComputeRestoredScroll( 12, 60, 0 ), 0 );		// no page to fit -- no division by it
	EXPECT_EQ( ComputeRestoredScroll( 12, 60, -4 ), 0 );
}

TEST( KeptSelection, FollowsThePickedServerToItsNewRow )
{
	const int before[] = { 7, 4, 9 };
	const int after[] = { 2, 7, 4, 9 };		// a busier server came in above them all
	EXPECT_EQ( 1, zx::ComputeKeptSelection( before, 3, 4, 1 ));
	EXPECT_EQ( 2, zx::ComputeKeptSelection( after, 4, 4, 1 ));
}

TEST( KeptSelection, FallsBackToTheRowWhereNothingIsPickedOrItLeft )
{
	const int servers[] = { 2, 7, 4 };
	EXPECT_EQ( 0, zx::ComputeKeptSelection( servers, 3, -1, -1 ));
	EXPECT_EQ( 1, zx::ComputeKeptSelection( servers, 3, -1, 1 ));
	EXPECT_EQ( 2, zx::ComputeKeptSelection( servers, 3, 9, 5 ));
	EXPECT_EQ( -1, zx::ComputeKeptSelection( nullptr, 0, 4, 2 ));
}

TEST( ReplyPing, CountsFromTheQuestionThatWasAnswered )
{
	EXPECT_EQ( 200, zx::ComputeReplyPing( 100200, 100000, 100000 ));
	EXPECT_EQ( 200, zx::ComputeReplyPing( 100200, 100000, 100040 )) << "asked again before the first answer came";
}

TEST( ReplyPing, ATimeWeNeverSentIsNotBelieved )
{
	EXPECT_EQ( 160, zx::ComputeReplyPing( 100200, 100100, 100040 )) << "later than the last question";
	EXPECT_EQ( 160, zx::ComputeReplyPing( 100200, 0, 100040 ));
	EXPECT_EQ( 160, zx::ComputeReplyPing( 100200, -1, 100040 ));
	EXPECT_EQ( 160, zx::ComputeReplyPing( 100200, 40200, 100040 )) << "a minute old";
	EXPECT_EQ( 59999, zx::ComputeReplyPing( 100200, 40201, 100040 ));
}

TEST( RestoredScroll, AlwaysLeavesTheWindowFullOfRealRows )
{
	// The invariant the drawing code depends on, swept rather than spot-checked: whatever comes back
	// must be a row that exists, and the page starting there must not run off the end.
	const int perPage = 14;
	for ( int total = 0; total <= 40; ++total )
	{
		for ( int remembered = -3; remembered <= 60; ++remembered )
		{
			const int first = ComputeRestoredScroll( remembered, total, perPage );

			EXPECT_GE( first, 0 ) << total << " / " << remembered;
			EXPECT_LE( first, ( total > 0 ) ? total - 1 : 0 ) << total << " / " << remembered;

			if ( total > perPage )
				EXPECT_GE( total - first, perPage ) << total << " / " << remembered;
			else
				EXPECT_EQ( 0, first ) << total << " / " << remembered;
		}
	}
}

// [MGOOOOOO] Eight bots on eight seats read as a white 0/8 in the list, and joining said 8/8, full.
TEST( ServerFull, GoesByEveryoneOnItAndNeverWithoutALimit )
{
	EXPECT_TRUE( ComputeServerFull( 8, 8 ));
	EXPECT_TRUE( ComputeServerFull( 9, 8 )) << "an admin's extra seat";
	EXPECT_FALSE( ComputeServerFull( 7, 8 ));
	EXPECT_FALSE( ComputeServerFull( 0, 8 ));
	EXPECT_FALSE( ComputeServerFull( 0, 0 )) << "no limit told";
	EXPECT_FALSE( ComputeServerFull( 3, 0 ));
}
