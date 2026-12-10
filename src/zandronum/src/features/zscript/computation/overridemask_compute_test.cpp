// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/overridemask_compute.h"

using zs::ComputeOverrideMask;
using zs::ComputeOverrideRunsHere;
using zs::ComputeOverrideSlot;
using zs::OverrideSlot;

namespace
{
	int baseA, baseB, mine;
}

TEST(OverrideMask, OnlySlotsHoldingAnotherFunctionAreOverrides)
{
	const void *table[3] = { &baseA, &mine, &baseB };
	const OverrideSlot slots[2] = { { 0, &baseA, 1 }, { 1, &baseB, 2 } };
	EXPECT_EQ(ComputeOverrideMask(table, 3, slots, 2), 2);
	const void *inherited[3] = { &baseA, &baseB, &baseB };
	EXPECT_EQ(ComputeOverrideMask(inherited, 3, slots, 2), 0);
}

TEST(OverrideMask, SlotsNeverFoundOrPastTheTableAreNot)
{
	const void *table[2] = { &mine, &mine };
	const OverrideSlot slots[3] = { { 0, nullptr, 1 }, { 5, &baseA, 2 }, { 1, &baseA, 4 } };
	EXPECT_EQ(ComputeOverrideMask(table, 2, slots, 3), 4);
	EXPECT_EQ(ComputeOverrideMask(nullptr, 0, slots, 3), 0);
}

TEST(OverrideMask, AClientSideObjectRunsItsOverridesWherePlayCodeDoesNot)
{
	EXPECT_TRUE(ComputeOverrideRunsHere(true, false));
	EXPECT_TRUE(ComputeOverrideRunsHere(false, true));
	EXPECT_TRUE(ComputeOverrideRunsHere(true, true));
	EXPECT_FALSE(ComputeOverrideRunsHere(false, false));
}

TEST(OverrideMask, ATableIsInBitOrderOnlyWhenEachBitIsItsPlace)
{
	struct Entry { uint64_t Bit; };
	constexpr Entry inOrder[] = { { 1 }, { 2 }, { 4 } };
	constexpr Entry swapped[] = { { 1 }, { 4 }, { 2 } };
	static_assert(zs::ComputeInBitOrder(inOrder), "in order");
	EXPECT_TRUE(zs::ComputeInBitOrder(inOrder));
	EXPECT_FALSE(zs::ComputeInBitOrder(swapped));
}

TEST(OverrideMask, ABitNamesItsSlot)
{
	EXPECT_EQ(ComputeOverrideSlot(1), 0);
	EXPECT_EQ(ComputeOverrideSlot(2), 1);
	EXPECT_EQ(ComputeOverrideSlot(4), 2);
	EXPECT_EQ(ComputeOverrideSlot(8), 3);
}
