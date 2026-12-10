// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "predtally_compute.h"

using namespace zx::netsnapshot;

TEST(PredTally, AnExactCorrectionCountsAndMissesNothing)
{
	PredTally t;
	ComputePredTallyAdd(t, 0, 0, 0);
	EXPECT_EQ(t.Compared, 1u);
	EXPECT_EQ(t.Missed, 0u);
	EXPECT_EQ(t.WorstXY, 0);
	EXPECT_EQ(t.WorstZ, 0);
}

TEST(PredTally, AUnitOffInEitherPlaneIsAMiss)
{
	PredTally t;
	ComputePredTallyAdd(t, 32768, -32767, 0);
	EXPECT_EQ(t.Missed, 0u);
	ComputePredTallyAdd(t, 32768, -32768, 0);
	EXPECT_EQ(t.Missed, 1u);
	ComputePredTallyAdd(t, 0, 0, -65536);
	EXPECT_EQ(t.Missed, 2u);
	EXPECT_EQ(t.Compared, 3u);
}

TEST(PredTally, TheWorstOfEachPlaneIsKept)
{
	PredTally t;
	ComputePredTallyAdd(t, -3 * 65536, 65536, 2 * 65536);
	ComputePredTallyAdd(t, 65536, 0, -5 * 65536);
	EXPECT_EQ(t.WorstXY, 4 * 65536);
	EXPECT_EQ(t.WorstZ, 5 * 65536);
}
