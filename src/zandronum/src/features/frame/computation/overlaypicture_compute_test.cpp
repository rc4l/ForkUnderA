// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/computation/overlaypicture_compute.h"

#include <gtest/gtest.h>

// [rc4l] The intermission draws nothing once Use is pressed, and the backend cleared those frames to black, so the next map melted in from black.
TEST(OverlayPicture, AnEmptyOverlayKeepsAPaintedOffscreenPicture)
{
	EXPECT_TRUE(zx::frame::ComputeOverlayKeepsPicture(true, true, 0));
	EXPECT_FALSE(zx::frame::ComputeOverlayKeepsPicture(true, true, 3));
	EXPECT_FALSE(zx::frame::ComputeOverlayKeepsPicture(true, false, 0));
	EXPECT_FALSE(zx::frame::ComputeOverlayKeepsPicture(false, true, 0));
}
