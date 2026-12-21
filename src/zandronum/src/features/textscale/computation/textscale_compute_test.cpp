// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/textscale/computation/textscale_compute.h"

#include <gtest/gtest.h>

using namespace zx::textscale;

// [Doruk-Aksoy] UZDoom's numbers: FN-TrenchFoot's title text was 2x at 1920x1080 there and 1x here.
TEST(TextScale, TheAutomaticScaleIsUZDoomsWholeMultipleOf640x400)
{
	EXPECT_EQ(1, ComputeAutoTextScale(1024, 640));
	EXPECT_EQ(2, ComputeAutoTextScale(1920, 1080));
	EXPECT_EQ(3, ComputeAutoTextScale(2560, 1440));
	EXPECT_EQ(5, ComputeAutoTextScale(3840, 2160));
	// [Doruk-Aksoy] A narrow screen takes the smaller side's multiple.
	EXPECT_EQ(2, ComputeAutoTextScale(1280, 1440));
	// [Doruk-Aksoy] Below 640x400 it stays whole.
	EXPECT_EQ(1, ComputeAutoTextScale(320, 200));
	EXPECT_EQ(1, ComputeAutoTextScale(0, 0));
}

TEST(TextScale, OffDrawsOnTheRealScreen)
{
	const VirtualScreen v = ComputeTextScaleScreen(false, 640, 480, 1920, 1080);
	EXPECT_EQ(1920, v.width);
	EXPECT_EQ(1080, v.height);
	EXPECT_FALSE(v.scaled);
}

TEST(TextScale, ASizeOfZeroIsTheScreenOverTheAutomaticScale)
{
	const VirtualScreen big = ComputeTextScaleScreen(true, 0, 0, 1920, 1080);
	EXPECT_EQ(960, big.width);
	EXPECT_EQ(540, big.height);
	EXPECT_TRUE(big.scaled);
	// [Doruk-Aksoy] Either side at 0 is automatic.
	EXPECT_EQ(960, ComputeTextScaleScreen(true, 640, 0, 1920, 1080).width);
	// [Doruk-Aksoy] A scale of 1 is the real screen, so nothing goes through the virtual one.
	const VirtualScreen small = ComputeTextScaleScreen(true, 0, 0, 1024, 640);
	EXPECT_EQ(1024, small.width);
	EXPECT_FALSE(small.scaled);
}

TEST(TextScale, AGivenSizeIsUsedAndScaledOnlyWhenItDiffers)
{
	const VirtualScreen v = ComputeTextScaleScreen(true, 640, 480, 1920, 1080);
	EXPECT_EQ(640, v.width);
	EXPECT_EQ(480, v.height);
	EXPECT_TRUE(v.scaled);
	EXPECT_FALSE(ComputeTextScaleScreen(true, 1920, 1080, 1920, 1080).scaled);
}

TEST(TextScale, AStoredSizeIsAutomaticAtZeroAndAtLeast32Otherwise)
{
	EXPECT_EQ(0, ComputeVirtualSizeSetting(0));
	EXPECT_EQ(0, ComputeVirtualSizeSetting(-5));
	EXPECT_EQ(32, ComputeVirtualSizeSetting(1));
	EXPECT_EQ(32, ComputeVirtualSizeSetting(31));
	EXPECT_EQ(640, ComputeVirtualSizeSetting(640));
}
