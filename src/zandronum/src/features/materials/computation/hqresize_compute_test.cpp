// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/materials/computation/hqresize_compute.h"

using namespace zx::materials;

// [Doruk-Aksoy] The pruning ran only from GL (Legacy)'s frame buffer, so a Linux or macOS backend's menu offered HQnX modes it never drew.
TEST(HqResize, OnlyMsvcBuildsOfferTheAssemblerModes)
{
	EXPECT_TRUE(ComputeHqResizeModeBuilt(6.0, false));
	EXPECT_FALSE(ComputeHqResizeModeBuilt(7.0, false));
	EXPECT_FALSE(ComputeHqResizeModeBuilt(9.0, false));
	EXPECT_TRUE(ComputeHqResizeModeBuilt(7.0, true));
	EXPECT_TRUE(ComputeHqResizeModeBuilt(0.0, true));
}
