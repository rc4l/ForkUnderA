// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "windowrefresh_compute.h"

#include <gtest/gtest.h>

using namespace zx::hosting;

TEST(WindowRefresh, OnlyWhenAskedAndNotTooOften)
{
	EXPECT_FALSE(ComputeWindowRefreshDue(false, 10000, 0));
	EXPECT_FALSE(ComputeWindowRefreshDue(true, 1000 + kWindowRefreshMs - 1, 1000));
	EXPECT_TRUE(ComputeWindowRefreshDue(true, 1000 + kWindowRefreshMs, 1000));
}

// [Doruk-Aksoy] A server up for 49 days wraps the clock and must not stop rewriting.
TEST(WindowRefresh, TheClockMayWrap)
{
	EXPECT_FALSE(ComputeWindowRefreshDue(true, 50, 0xffffffffu - 100));
	EXPECT_TRUE(ComputeWindowRefreshDue(true, 150, 0xffffffffu - 100));
}

// [Doruk-Aksoy] 5,914 deaths in one tic, as on NT2F MAP32, make one rewrite.
TEST(WindowRefresh, AMassKillRewritesOnce)
{
	int writes = 0;
	uint32_t last = 0;
	for (int death = 0; death < 5914; ++death)
	{
		if (!ComputeWindowRefreshDue(true, 5000, last))
			continue;
		++writes;
		last = 5000;
	}
	EXPECT_EQ(1, writes);
}
