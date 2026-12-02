// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/umapinfo/computation/maplabel_compute.h"

using namespace zx::umapinfo;

TEST(MapNamePrefix, ALabelWinsOverTheSetting)
{
	EXPECT_EQ("E1: ", ComputeMapNamePrefix("E1", "MAP01", 0, true));
	EXPECT_EQ("", ComputeMapNamePrefix("*", "MAP01", 1, false));
}

TEST(MapNamePrefix, WithoutALabelTheSettingPicksTheLumpName)
{
	EXPECT_EQ("", ComputeMapNamePrefix("", "MAP01", 0, false));
	EXPECT_EQ("MAP01: ", ComputeMapNamePrefix("", "MAP01", 1, true));
	EXPECT_EQ("MAP01: ", ComputeMapNamePrefix("", "MAP01", 2, false));
	EXPECT_EQ("", ComputeMapNamePrefix("", "MAP01", 2, true));
}
