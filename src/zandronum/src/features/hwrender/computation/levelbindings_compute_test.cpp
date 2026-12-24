// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/levelbindings_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] The names are the shaders' own, one per buffer, and nothing past the list.
TEST(LevelBindings, EachBufferHasTheShadersName)
{
	EXPECT_STREQ(ComputeLevelBufferName(kLevelPieces), "Pieces");
	EXPECT_STREQ(ComputeLevelBufferName(kLevelStackVis), "StackVis");
	EXPECT_STREQ(ComputeLevelBufferName(kLevelDynData), "DynData");
	EXPECT_STREQ(ComputeLevelBufferName(kLevelModelGeo), "ModelGeo");
	EXPECT_STREQ(ComputeLevelBufferName(kLevelSectorLight), "SectorLight");
	EXPECT_STREQ(ComputeLevelBufferName(kLevelFlatHeights), "FlatHeights");
	for (int a = 0; a < kLevelBuffers; a++)
		for (int b = a + 1; b < kLevelBuffers; b++) EXPECT_STRNE(ComputeLevelBufferName(a), ComputeLevelBufferName(b));
	EXPECT_EQ(ComputeLevelBufferName(-1), nullptr);
	EXPECT_EQ(ComputeLevelBufferName(kLevelBuffers), nullptr);
}

// [Doruk-Aksoy] A binding holding the current buffers is current, one holding an old or no buffer is stale, and a buffer not made yet asks nothing.
TEST(LevelBindings, StaleIsAnyBufferNotTheCurrentOne)
{
	int a = 0, b = 0, old = 0;
	const void *current[3] = { &a, &b, nullptr };
	const void *same[3] = { &a, &b, nullptr };
	EXPECT_EQ(ComputeStaleLevelBuffers(same, current, 3), 0);
	const void *replaced[3] = { &a, &old, nullptr };
	EXPECT_EQ(ComputeStaleLevelBuffers(replaced, current, 3), 1);
	const void *unbound[3] = { nullptr, nullptr, &old };
	EXPECT_EQ(ComputeStaleLevelBuffers(unbound, current, 3), 2);
	EXPECT_EQ(ComputeStaleLevelBuffers(unbound, current, 0), 0);
}

TEST(LevelBindings, ATableHoldsAQuarterSpareAndAFloor)
{
	EXPECT_EQ(1024u, ComputeLevelTableCapacity(0));
	EXPECT_EQ(1024u, ComputeLevelTableCapacity(-5));
	EXPECT_EQ(1024u, ComputeLevelTableCapacity(800));
	EXPECT_EQ(4430u, ComputeLevelTableCapacity(3544));
}
