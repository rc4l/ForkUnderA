// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gc-pace/computation/gcpace_compute.h"

#include <gtest/gtest.h>

using namespace zx::gcpace;

namespace {

const size_t kMB = 1024 * 1024;

// [Doruk-Aksoy] The tics a collection of `work` takes after one of `last`, and the most any of them did.
unsigned TicsOf(size_t work, size_t last, size_t &most)
{
	unsigned tic = 0;
	most = 0;
	for (size_t done = 0; done < work; tic++)
	{
		const size_t now = ComputeTicWork(last, tic);
		most = now > most ? now : most;
		done += now;
	}
	return tic;
}

} // namespace

TEST(GcPace, ASmallHeapGrowsByThePauseAndALargeOneByNoMoreThanTheLimit)
{
	EXPECT_EQ(ComputeThreshold(100 * 1000 * 1000, 150), size_t(150 * 1000 * 1000));
	EXPECT_EQ(ComputeThreshold(960 * kMB, 150), 960 * kMB + kMostGrowth);
	EXPECT_EQ(ComputeThreshold(100 * 1000 * 1000, 80), size_t(80 * 1000 * 1000));
}

TEST(GcPace, ACollectionLikeTheLastIsSpreadOverTheCycleEvenly)
{
	size_t most;
	EXPECT_EQ(TicsOf(700 * kMB, 700 * kMB, most), kCycleTics);
	EXPECT_EQ(most, 10 * kMB);
}

TEST(GcPace, ATicDoesSomeWorkWhenTheLastCollectionWasSmallOrThereWasNone)
{
	EXPECT_EQ(ComputeTicWork(0, 0), kLeastWork);
	EXPECT_EQ(ComputeTicWork(1000, 3), kLeastWork);
}

TEST(GcPace, ACollectionFarLargerThanTheLastStillEnds)
{
	size_t most;
	EXPECT_LT(TicsOf(40 * kMB, 0, most), 6 * kCycleTics);
	EXPECT_LE(most, 6 * kLeastWork);
}
