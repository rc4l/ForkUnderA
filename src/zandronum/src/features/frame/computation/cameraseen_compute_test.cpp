// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/computation/cameraseen_compute.h"

#include <gtest/gtest.h>

using namespace zx::frame;

TEST(CamerasSeen, ACameraIsSeenWhenAnyWalkedSurfaceShowsIt)
{
	CamerasSeen seen;
	seen.Begin({ 40, 7, 99 });
	for (int t : { 12, 99, 3, 12, 40, 5000, -1 }) seen.Note(t);
	EXPECT_TRUE(seen.Seen(40));
	EXPECT_FALSE(seen.Seen(7));
	EXPECT_TRUE(seen.Seen(99));
	EXPECT_FALSE(seen.Seen(12)) << "a surface's texture that is no camera's";
	EXPECT_FALSE(seen.Seen(5000));
	EXPECT_FALSE(seen.Seen(-1));
}

TEST(CamerasSeen, ACameraIsAskedForUntilItIsSeen)
{
	CamerasSeen seen;
	seen.Begin({ 40 });
	EXPECT_TRUE(seen.Asks(40));
	EXPECT_FALSE(seen.Asks(12));
	EXPECT_FALSE(seen.Asks(-1));
	EXPECT_FALSE(seen.Asks(5000));
	seen.Note(40);
	EXPECT_FALSE(seen.Asks(40));
}

// [Doruk-Aksoy] The table is kept from frame to frame, so what one saw must not read as the next's.
TEST(CamerasSeen, AFrameStartsWithNothingSeen)
{
	CamerasSeen seen;
	seen.Begin({ 5, -1 });
	seen.Note(5);
	seen.Begin({ 5, 2 });
	EXPECT_FALSE(seen.Seen(5));
	seen.Note(2);
	seen.Begin({});
	seen.Note(2);
	EXPECT_FALSE(seen.Seen(2));
	EXPECT_FALSE(seen.Seen(5));
}
