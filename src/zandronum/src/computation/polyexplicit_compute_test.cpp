// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "computation/polyexplicit_compute.h"

using namespace zx;

TEST(PolyExplicitOrder, SortsByOrderNumber)
{
	EXPECT_EQ(ComputeExplicitLineOrder({ 3, 1, 2 }), (std::vector<unsigned>{ 1, 2, 0 }));
}

TEST(PolyExplicitOrder, ASkippedNumberIsNoGapAsUZDoomTakesIt)
{
	// [Doruk-Aksoy] Penthouse's poly 13 has no line numbered 1, which stopped ours with "Missing explicit line 1".
	EXPECT_EQ(ComputeExplicitLineOrder({ 4, 2, 7 }), (std::vector<unsigned>{ 1, 0, 2 }));
}

TEST(PolyExplicitOrder, OneNumberKeepsTheMapsOrder)
{
	EXPECT_EQ(ComputeExplicitLineOrder({ 2, 1, 2, 1 }), (std::vector<unsigned>{ 1, 3, 0, 2 }));
	EXPECT_TRUE(ComputeExplicitLineOrder({}).empty());
}
