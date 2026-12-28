// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/meshroom_compute.h"

#include <gtest/gtest.h>

using namespace zx::levelmesh;

// [Doruk-Aksoy] A range is kept while its surface fits, and a larger one leaves room in whole triangles.
TEST(MeshRoomCompute, KeepsWhatFitsAndLeavesRoom)
{
	EXPECT_EQ(ComputeRoomyCount(6, 12), 12);
	EXPECT_EQ(ComputeRoomyCount(12, 12), 12);
	EXPECT_EQ(ComputeRoomyCount(6, 0), 12);
	EXPECT_EQ(ComputeRoomyCount(9, 6), 24);
	EXPECT_EQ(ComputeRoomyCount(15, 12), 24);
	for (int count = 3; count < 300; count += 3)
	{
		const int room = ComputeRoomyCount(count, 0);
		EXPECT_GE(room, count + 6);
		EXPECT_EQ(room % 3, 0);
	}
}
