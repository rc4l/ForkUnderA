// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/spareslots_compute.h"

using namespace zx::hwrender;

namespace {

const int kStone = 0, kGlass = 0;
const auto kAlways = [](unsigned) { return true; };

} // namespace

TEST(SpareSlots, APlaceSuitsOnlyItsOwnKind)
{
	SpareSlots spare;
	const SpareSlotKey key = { &kStone, &kGlass, 0, 12 };
	EXPECT_EQ(spare.Take(key, kAlways), -1);
	spare.Give(key, 7);
	EXPECT_EQ(spare.Take({ &kGlass, &kGlass, 0, 12 }, kAlways), -1);
	EXPECT_EQ(spare.Take({ &kStone, &kStone, 0, 12 }, kAlways), -1);
	EXPECT_EQ(spare.Take({ &kStone, &kGlass, 1, 12 }, kAlways), -1);
	EXPECT_EQ(spare.Take({ &kStone, &kGlass, 0, 24 }, kAlways), -1);
	EXPECT_EQ(spare.Take(key, kAlways), 7);
	EXPECT_EQ(spare.Take(key, kAlways), -1);
}

TEST(SpareSlots, OneTakenBackMeanwhileIsForgotten)
{
	SpareSlots spare;
	const SpareSlotKey key = { &kStone, &kStone, 2, 6 };
	spare.Give(key, 3);
	spare.Give(key, 4);
	EXPECT_EQ(spare.Take(key, [](unsigned slot) { return slot != 4; }), 3);
	EXPECT_EQ(spare.Take(key, kAlways), -1);
	spare.Give(key, 5);
	spare.Clear();
	EXPECT_EQ(spare.Take(key, kAlways), -1);
}
