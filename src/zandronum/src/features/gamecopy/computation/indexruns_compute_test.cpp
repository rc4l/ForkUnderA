// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for indexruns_compute: each key's index, asked once a run of equal neighbours.
#include <gtest/gtest.h>

#include "features/gamecopy/computation/indexruns_compute.h"

using namespace zx::gamecopy;

TEST(IndexRuns, AsksOnceForEachRunOfEqualKeys)
{
	const int keys[] = { 5, 5, 7, 5, 5, 5 };
	int asked = 0;
	int out[6] = {};
	ComputeIndexRuns(keys, 6, [&](int k) { asked++; return k * 10; }, out);
	const int want[] = { 50, 50, 70, 50, 50, 50 };
	for (int i = 0; i < 6; i++) EXPECT_EQ(want[i], out[i]);
	EXPECT_EQ(3, asked);
	ComputeIndexRuns(keys, 0, [&](int k) { asked++; return k; }, out);
	EXPECT_EQ(3, asked);
}
