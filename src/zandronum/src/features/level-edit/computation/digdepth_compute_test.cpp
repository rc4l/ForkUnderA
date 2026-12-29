// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/digdepth_compute.h"
#include "features/level-edit/computation/digplan_compute.h"

#include <gtest/gtest.h>

using namespace zx::leveledit;

TEST(DigDepth, EachRuleReadsTheDigsItsWay)
{
	const DigRecord first = ComputeDigRecord(32, 1, 100), deep = ComputeDigRecord(48, 2, 100), last = ComputeDigRecord(16, 3, 100);
	// [Doruk-Aksoy] Joined out of order, as pits that meet late are.
	DigRecord r = ComputeJoinedRecord(ComputeJoinedRecord(deep, last), first);
	r.area = 200;
	EXPECT_EQ(r.depths.size(), 3u);
	EXPECT_EQ(ComputeDigDepth(r, kDigDeepest, 0), 48);
	EXPECT_EQ(ComputeDigDepth(r, kDigShallowest, 0), 16);
	EXPECT_EQ(ComputeDigDepth(r, kDigSum, 0), 96);
	EXPECT_EQ(ComputeDigDepth(r, kDigAverage, 0), 32);
	EXPECT_EQ(ComputeDigDepth(r, kDigVolume, 0), 48);
	EXPECT_EQ(ComputeDigDepth(r, kDigNewest, 0), 16);
	EXPECT_EQ(ComputeDigDepth(r, kDigOldest, 0), 32);
	EXPECT_EQ(ComputeDigDepth(r, kDigSum, 64), 64);
	EXPECT_EQ(ComputeDigDepth(r, kDigShallowest, 64), 16);
}

TEST(DigDepth, PartsThatMeetAgainCountADigOnce)
{
	const DigRecord first = ComputeDigRecord(32, 1, 100), part = ComputePartRecord(first, 25), rest = ComputePartRecord(first, 75);
	const DigRecord r = ComputeJoinedRecord(ComputeJoinedRecord(part, ComputeDigRecord(16, 2, 25)), rest);
	EXPECT_EQ(ComputeDigDepth(r, kDigSum, 0), 48);
	EXPECT_EQ(ComputeDigDepth(r, kDigAverage, 0), 24);
	EXPECT_EQ(r.volume, 3600);
}

TEST(DigDepth, APartIsAsDeepAsTheWhole)
{
	const DigRecord part = ComputePartRecord(ComputeDigRecord(32, 1, 100), 25);
	EXPECT_EQ(part.volume, 800);
	EXPECT_EQ(ComputeDigDepth(part, kDigVolume, 0), 32);
}
