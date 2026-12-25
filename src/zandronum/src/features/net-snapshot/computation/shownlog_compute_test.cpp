// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: shownlog_compute_test.cpp
//
// Description: The frames kept of one player: none before they are asked for,
// each once, nobody else's, and a count of those past the room there is.
//
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include "features/net-snapshot/computation/shownlog_compute.h"

using namespace zx::netsnapshot;

static SnapShownFrame sl_Frame(int tic)
{
	SnapShownFrame f = SnapShownFrame();
	f.tic = tic;
	f.at[1] = fixed_t::FromRaw(tic * 100);
	return f;
}

TEST(ShownLog, KeepsAPlayersFramesOnceTheyAreAskedForAndGivesEachOnce)
{
	SnapShownLog log;
	std::vector<SnapShownFrame> out(3);
	ComputeShownNote(log, 1, sl_Frame(5));
	EXPECT_EQ(0u, ComputeShownTake(log, 1, out));
	EXPECT_TRUE(out.empty());
	ComputeShownNote(log, 1, sl_Frame(6));
	ComputeShownNote(log, 2, sl_Frame(6));
	ComputeShownNote(log, 1, sl_Frame(7));
	EXPECT_EQ(0u, ComputeShownTake(log, 1, out));
	ASSERT_EQ(2u, out.size());
	EXPECT_EQ(6, out[0].tic);
	EXPECT_EQ(7, out[1].tic);
	EXPECT_EQ(700, out[1].at[1].Raw());
	EXPECT_EQ(0u, ComputeShownTake(log, 1, out));
	EXPECT_TRUE(out.empty());
}

TEST(ShownLog, AnotherPlayerStartsItAgain)
{
	SnapShownLog log;
	std::vector<SnapShownFrame> out;
	ComputeShownTake(log, 1, out);
	ComputeShownNote(log, 1, sl_Frame(6));
	ComputeShownTake(log, 2, out);
	EXPECT_TRUE(out.empty());
	ComputeShownNote(log, 2, sl_Frame(7));
	ComputeShownTake(log, 2, out);
	ASSERT_EQ(1u, out.size());
	EXPECT_EQ(7, out[0].tic);
}

TEST(ShownLog, CountsTheFramesPastItsRoomTillTheyAreTaken)
{
	SnapShownLog log;
	std::vector<SnapShownFrame> out;
	ComputeShownTake(log, 0, out);
	for (unsigned int i = 0; i < SNAP_SHOWN_FRAMES + 3; ++i)
		ComputeShownNote(log, 0, sl_Frame((int)i));
	EXPECT_EQ(3u, ComputeShownTake(log, 0, out));
	ASSERT_EQ((size_t)SNAP_SHOWN_FRAMES, out.size());
	EXPECT_EQ(0, out[0].tic);
	EXPECT_EQ(0u, ComputeShownTake(log, 0, out));
}
