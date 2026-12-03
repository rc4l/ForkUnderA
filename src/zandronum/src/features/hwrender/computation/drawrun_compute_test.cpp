// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/drawrun_compute.h"

#include <gtest/gtest.h>

using namespace zx::hwrender;

TEST(DrawRun, QuadsThatFollowOnGoInOneDraw)
{
	DrawRun run = { 0, 0 }, out = { 99, 99 };
	EXPECT_FALSE(ComputeDrawRunAppend(run, 12, 6, out)) << "the first quad starts the run";
	EXPECT_FALSE(ComputeDrawRunAppend(run, 18, 6, out));
	EXPECT_FALSE(ComputeDrawRunAppend(run, 24, 6, out));
	EXPECT_EQ(12u, run.first);
	EXPECT_EQ(18u, run.count);
	EXPECT_EQ(99u, out.first) << "nothing drawn yet";
}

TEST(DrawRun, AGapEndsTheRunAndStartsAnother)
{
	DrawRun run = { 0, 0 }, out = { 0, 0 };
	ComputeDrawRunAppend(run, 0, 6, out);
	ComputeDrawRunAppend(run, 6, 6, out);
	ASSERT_TRUE(ComputeDrawRunAppend(run, 18, 6, out)) << "quad 2 was skipped";
	EXPECT_EQ(0u, out.first);
	EXPECT_EQ(12u, out.count);
	EXPECT_EQ(18u, run.first);
	EXPECT_EQ(6u, run.count);
}

TEST(DrawRun, AFlushDrawsWhatIsHeldAndOnlyOnce)
{
	DrawRun run = { 0, 0 }, out = { 0, 0 };
	EXPECT_FALSE(ComputeDrawRunFlush(run, out)) << "an empty run draws nothing";
	ComputeDrawRunAppend(run, 30, 6, out);
	ASSERT_TRUE(ComputeDrawRunFlush(run, out));
	EXPECT_EQ(30u, out.first);
	EXPECT_EQ(6u, out.count);
	EXPECT_EQ(0u, run.count);
	EXPECT_FALSE(ComputeDrawRunFlush(run, out));
	EXPECT_FALSE(ComputeDrawRunAppend(run, 36, 6, out)) << "after a flush the next quad starts afresh, even where it follows on";
	EXPECT_EQ(36u, run.first);
}
