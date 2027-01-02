// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/meshceiling_compute.h"

#include <gtest/gtest.h>

using namespace zx::levelmesh;

TEST(MeshCeiling, ASmallLevelKeepsTheFloor)
{
	EXPECT_EQ(ComputeMeshVertexCeiling(0), kMeshVertexFloor);
	EXPECT_EQ(ComputeMeshVertexCeiling(kMeshVertexFloor / 2), kMeshVertexFloor);
}

TEST(MeshCeiling, ABigLevelMayGrowByWhatItBaked)
{
	EXPECT_EQ(ComputeMeshVertexCeiling(3497532u), 6995064u);
}

TEST(MeshCeiling, NoLevelPassesTheLimit)
{
	EXPECT_EQ(ComputeMeshVertexCeiling(kMeshVertexLimit / 2), kMeshVertexLimit);
	EXPECT_EQ(ComputeMeshVertexCeiling(0xFFFFFFFFu), kMeshVertexLimit);
}

TEST(MeshCeiling, TheLimitHoldsArLuminaesBake)
{
	EXPECT_TRUE(ComputeMeshHasRoom(3497526u, 6u, kMeshVertexLimit));
}

TEST(MeshCeiling, RoomEndsAtTheCeilingWithoutWrapping)
{
	EXPECT_TRUE(ComputeMeshHasRoom(94u, 6u, 100u));
	EXPECT_FALSE(ComputeMeshHasRoom(95u, 6u, 100u));
	EXPECT_FALSE(ComputeMeshHasRoom(101u, 0u, 100u));
	EXPECT_FALSE(ComputeMeshHasRoom(50u, 0xFFFFFFFFu, 100u));
}
