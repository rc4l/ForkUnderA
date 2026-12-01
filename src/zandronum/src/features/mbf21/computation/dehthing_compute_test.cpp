// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehthing_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

TEST(DehThing, BloodColorTakesUZDoomsNineColours)
{
	EXPECT_EQ(0u, ComputeDehBloodColor(0));
	EXPECT_EQ(0xffcccccc, ComputeDehBloodColor(1));
	EXPECT_EQ(0xff63af57, ComputeDehBloodColor(2));
	EXPECT_EQ(0xffff8000, ComputeDehBloodColor(8));
}

TEST(DehThing, BloodColorOutsideTheTableIsDoomsRed)
{
	EXPECT_EQ(0u, ComputeDehBloodColor(9));
	EXPECT_EQ(0u, ComputeDehBloodColor(-1));
}
