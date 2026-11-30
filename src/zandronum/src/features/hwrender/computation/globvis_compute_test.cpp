// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "features/hwrender/computation/globvis_compute.h"
#include <gtest/gtest.h>

using zx::hwrender::ComputeGlobVis;
using zx::hwrender::GlobVisView;

// [Doruk-Aksoy] A 1024x640 window, AspectMultiplier 40 and AspectBaseHeight 500 at 1.6, worked through R_GetGlobVis by hand.
static const GlobVisView kWide = { 1024, 640, 1024, 512, 1.0, false, 40, 500 };

// [Doruk-Aksoy] Mode 8 read darker than UZDoom's at every distance until this constant drove it.
TEST(GlobVis, AWideViewAtTheDefaultVisibilityIsForty)
{
	EXPECT_DOUBLE_EQ(40.0, ComputeGlobVis(kWide, 8.0));
	EXPECT_DOUBLE_EQ(80.0, ComputeGlobVis(kWide, 16.0));
}

TEST(GlobVis, ATallViewScalesItsHeightInstead)
{
	const GlobVisView tall = { 1280, 1024, 1280, 640, 1.0, true, 45, 640 };
	EXPECT_DOUBLE_EQ(40.0, ComputeGlobVis(tall, 8.0));
}

TEST(GlobVis, VisibilityIsClampedToUZDoomsRangeThenToTheWallLimit)
{
	const double wallLimit = 32767.0 / 192.0;
	EXPECT_NEAR(160.0 * wallLimit / 32.0, ComputeGlobVis(kWide, 300.0), 1e-9);
	EXPECT_NEAR(-160.0 * wallLimit / 32.0, ComputeGlobVis(kWide, -300.0), 1e-9);
	EXPECT_NEAR(160.0 * wallLimit / 32.0, ComputeGlobVis(kWide, 204.7), 1e-9);
	GlobVisView roomy = kWide;
	// [Doruk-Aksoy] A focal tangent of 4 lifts the wall limit to 32767 / 48, past the clamp, and cancels out of the result.
	roomy.focalTangent = 4.0;
	EXPECT_NEAR(160.0 * 204.7 / 32.0, ComputeGlobVis(roomy, 300.0), 1e-9);
	EXPECT_NEAR(-160.0 * 204.7 / 32.0, ComputeGlobVis(roomy, -300.0), 1e-9);
	EXPECT_DOUBLE_EQ(-40.0, ComputeGlobVis(kWide, -8.0));
}

TEST(GlobVis, AViewWithNoSizeHasNone)
{
	GlobVisView none = kWide;
	none.viewW = 0;
	EXPECT_EQ(0.0, ComputeGlobVis(none, 8.0));
	none = kWide; none.screenW = 0;
	EXPECT_EQ(0.0, ComputeGlobVis(none, 8.0));
	none = kWide; none.screenH = 0;
	EXPECT_EQ(0.0, ComputeGlobVis(none, 8.0));
	none = kWide; none.focalTangent = 0;
	EXPECT_EQ(0.0, ComputeGlobVis(none, 8.0));
	none = kWide; none.aspectMultiplier = 0;
	EXPECT_EQ(0.0, ComputeGlobVis(none, 8.0));
}
