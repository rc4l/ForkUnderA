// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for publishedframe_compute: two slots a texture, none past the table or for no texture.
#include <gtest/gtest.h>

#include "features/materials/computation/publishedframe_compute.h"

using namespace zx::materials;

TEST(PublishedFrame, TwoSlotsATextureWithinTheTable)
{
	EXPECT_EQ(0, ComputePublishedSlot(0, false, 4));
	EXPECT_EQ(3, ComputePublishedSlot(1, true, 4));
	EXPECT_EQ(-1, ComputePublishedSlot(2, false, 4));
	EXPECT_EQ(-1, ComputePublishedSlot(-1, true, 4));
	EXPECT_EQ(6, ComputePublishedSlots(3));
	EXPECT_EQ(0, ComputePublishedSlots(0));
	EXPECT_EQ(0, ComputePublishedSlots(-2));
}
