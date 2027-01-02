// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/jobs/computation/runstart_compute.h"

#include <gtest/gtest.h>

#include <vector>

using zx::jobs::ComputeRunStart;

TEST(RunStart, ChunksHoldEachKeyWholeAndEveryItemOnce)
{
	const std::vector<int> keys = { 1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 4, 5, 5 };
	const int count = (int)keys.size();
	const auto keyOf = [&](int i) { return keys[i]; };
	for (int chunk = 1; chunk <= count; chunk++)
	{
		std::vector<int> owner(6, -1);
		int next = 0;
		for (int lo = 0; lo < count; lo += chunk)
		{
			const int hi = lo + chunk < count ? lo + chunk : count;
			const int from = ComputeRunStart(lo, count, keyOf), to = ComputeRunStart(hi, count, keyOf);
			for (int i = from; i < to; i++)
			{
				EXPECT_EQ(next++, i);
				if (owner[keys[i]] < 0) owner[keys[i]] = lo;
				EXPECT_EQ(owner[keys[i]], lo);
			}
		}
		EXPECT_EQ(count, next);
	}
}

TEST(RunStart, TheListsEndsStayWhereTheyAre)
{
	const auto same = [](int) { return 7; };
	EXPECT_EQ(0, ComputeRunStart(0, 4, same));
	EXPECT_EQ(4, ComputeRunStart(4, 4, same));
	EXPECT_EQ(4, ComputeRunStart(1, 4, same));
}
