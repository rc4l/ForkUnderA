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

// [Doruk-Aksoy] An hqNx setting (4-6) always runs the C scaler, as UZDoom's mode 2 does, where an opaque texture once ran the assembler one and came out softer.
TEST(HqResize, HqNxSettingsRunTheCScaler)
{
	for (int s = 4; s <= 6; s++)
	{
		EXPECT_EQ(s, ComputeHqResizeScaler(s, false, true));
		EXPECT_EQ(s, ComputeHqResizeScaler(s, true, true));
	}
}

// [Doruk-Aksoy] The assembler settings (7-9) run the C scaler for a texture with alpha, which the assembler loses, as UZDoom's mode 3 does, and wherever the assembler is not built.
TEST(HqResize, AssemblerSettingsFallBackForAlpha)
{
	EXPECT_EQ(7, ComputeHqResizeScaler(7, false, true));
	EXPECT_EQ(4, ComputeHqResizeScaler(7, true, true));
	EXPECT_EQ(6, ComputeHqResizeScaler(9, true, true));
	EXPECT_EQ(5, ComputeHqResizeScaler(8, false, false));
}

// [Doruk-Aksoy] The scaleNx settings run as they are, and anything outside 1-9 runs none.
TEST(HqResize, OtherSettingsRunAsTheyAre)
{
	EXPECT_EQ(2, ComputeHqResizeScaler(2, true, true));
	EXPECT_EQ(0, ComputeHqResizeScaler(0, false, true));
	EXPECT_EQ(0, ComputeHqResizeScaler(10, false, true));
	EXPECT_EQ(0, ComputeHqResizeScaler(-1, false, true));
}
