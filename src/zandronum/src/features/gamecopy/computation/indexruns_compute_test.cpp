// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for indexruns_compute: each key's index, asked once a run of equal neighbours and written only when it changed.
#include <gtest/gtest.h>

#include "features/gamecopy/computation/indexruns_compute.h"

#include <vector>

using namespace zx::gamecopy;

TEST(IndexRuns, AsksOnceForEachRunOfEqualKeys)
{
	const int keys[] = { 5, 5, 7, 5, 5, 5 };
	int asked = 0;
	int out[6] = {};
	std::vector<KeyRun<int>> runs;
	ComputeKeyRuns(keys, 6, runs);
	ASSERT_EQ(3u, runs.size());
	ComputeRunIndices(runs, 6, [&](int k) { asked++; return k * 10; }, out);
	const int want[] = { 50, 50, 70, 50, 50, 50 };
	for (int i = 0; i < 6; i++) EXPECT_EQ(want[i], out[i]);
	EXPECT_EQ(3, asked);
}

TEST(IndexRuns, WritesOnlyTheRunsWhoseIndexChanged)
{
	const int keys[] = { 5, 5, 7 };
	int out[3] = {};
	std::vector<KeyRun<int>> runs;
	ComputeKeyRuns(keys, 3, runs);
	ComputeRunIndices(runs, 3, [](int k) { return k; }, out);
	// [Doruk-Aksoy] A mark over what was written shows which are written again.
	for (int &o : out) o = -9;
	ComputeRunIndices(runs, 3, [](int k) { return k == 7 ? 70 : k; }, out);
	EXPECT_EQ(-9, out[0]);
	EXPECT_EQ(-9, out[1]);
	EXPECT_EQ(70, out[2]);
	// [Doruk-Aksoy] Runs made again are all written, since what out holds is no longer known.
	ComputeKeyRuns(keys, 3, runs);
	ComputeRunIndices(runs, 3, [](int k) { return k; }, out);
	EXPECT_EQ(5, out[0]);
	EXPECT_EQ(7, out[2]);
}

TEST(IndexRuns, NoKeysMakeNoRuns)
{
	std::vector<KeyRun<int>> runs(4);
	ComputeKeyRuns((const int *)NULL, 0, runs);
	EXPECT_TRUE(runs.empty());
	int asked = 0;
	ComputeRunIndices(runs, 0, [&](int k) { asked++; return k; }, (int *)NULL);
	EXPECT_EQ(0, asked);
}
