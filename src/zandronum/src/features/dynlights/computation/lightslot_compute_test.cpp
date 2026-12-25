// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/dynlights/computation/lightslot_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <set>

using namespace zx::dynlights;

// [Doruk-Aksoy] However lights come and go, no two living ones share a slot, and the slots stay as few as the most lights alive at once.
TEST(LightSlot, LivingLightsNeverShareASlotAndGivenBackOnesAreUsedAgain)
{
	SlotPool pool;
	std::set<int> held;
	unsigned seed = 5;
	size_t most = 0;
	for (int i = 0; i < 2000; i++)
	{
		seed = seed * 1103515245u + 12345u;
		if (held.empty() || (seed >> 16) % 5 < 3)
		{
			EXPECT_TRUE(held.insert(ComputeTakeSlot(pool)).second);
			if (held.size() > most) most = held.size();
		}
		else
		{
			const int slot = *held.begin();
			held.erase(held.begin());
			ComputeGiveSlot(pool, slot);
		}
	}
	EXPECT_EQ((int)most, pool.made);
}
