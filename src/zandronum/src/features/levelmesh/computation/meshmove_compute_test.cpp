// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/meshmove_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <vector>

#include "features/levelmesh/computation/wallbatch_compute.h"

using namespace zx::levelmesh;

namespace {

MeshVertex V(float x, float y, float z, float u, float v)
{
	MeshVertex m;
	m.Set(x, z, y, u, v);
	return m;
}

WallPoints Wall(float x1, float y1, float x2, float y2, const std::vector<float> &divided = {})
{
	WallPoints p;
	p.Add(x1, y1, 0);
	p.Add(x2, y2, 1);
	for (float part : divided)
		p.Add(x1 + part * (x2 - x1), y1 + part * (y2 - y1), part);
	return p;
}

} // namespace

TEST(MeshMove, SaysWhatAWallWhosePointsMovedNeeds)
{
	const WallPoints was = Wall(0, 0, 64, 0);
	EXPECT_EQ(ComputeWallMove(was, was), kWallStays);
	EXPECT_EQ(ComputeWallMove(was, Wall(10, 5, 74, 5)), kWallMoves);
	EXPECT_EQ(ComputeWallMove(was, Wall(0, 0, 0, 64)), kWallMoves);
	EXPECT_EQ(ComputeWallMove(was, Wall(0, 0, 65, 0)), kWallChanges);
	EXPECT_EQ(ComputeWallMove(WallPoints(), WallPoints()), kWallChanges);
	// [Doruk-Aksoy] One so short that a vertex could be at either end.
	EXPECT_EQ(ComputeWallMove(Wall(0, 0, 0.0625f, 0), Wall(1, 0, 1.0625f, 0)), kWallChanges);
	// [Doruk-Aksoy] Divided at one place, at another, and nowhere.
	EXPECT_EQ(ComputeWallMove(Wall(0, 0, 64, 0, { 0.25f }), Wall(8, 0, 72, 0, { 0.25f })), kWallMoves);
	EXPECT_EQ(ComputeWallMove(Wall(0, 0, 64, 0, { 0.25f }), Wall(0, 0, 64, 0, { 0.5f })), kWallChanges);
	EXPECT_EQ(ComputeWallMove(Wall(0, 0, 64, 0, { 0.25f }), was), kWallChanges);
}

TEST(MeshMove, AWallWithMorePointsThanItHoldsHasNone)
{
	const std::vector<float> most(kMaxWallPoints - 2, 0.5f), more(kMaxWallPoints - 1, 0.5f), many(kMaxWallPoints + 3, 0.5f);
	EXPECT_EQ(Wall(0, 0, 64, 0, most).count, kMaxWallPoints);
	EXPECT_EQ(Wall(0, 0, 64, 0, more).count, 0);
	EXPECT_EQ(Wall(0, 0, 64, 0, many).count, 0);
}

TEST(MeshMove, PutsAWallAtItsNewPointsWithAllElseAsItWas)
{
	const WallPoints was = Wall(0, 0, 64, 0, { 0.5f }), now = Wall(100, 200, 100, 264, { 0.5f });
	std::vector<MeshVertex> quad = { V(0, 0, 0, 0, 1), V(0, 0, 128, 0, 0), V(64.01f, 0, 128, 1, 0), V(0, 0, 0, 0, 1), V(64, 0, 128, 1, 0), V(32, 0, 0, 0.5f, 1) };
	const std::vector<MeshVertex> before = quad;
	ASSERT_TRUE(ComputeMoveVertices(quad.data(), unsigned(quad.size()), was, now));
	for (size_t i = 0; i < quad.size(); i++)
	{
		EXPECT_EQ(quad[i].x, 100) << i;
		EXPECT_EQ(quad[i].y, before[i].x < 16 ? 200 : before[i].x < 48 ? 232 : 264) << i;
		EXPECT_EQ(quad[i].z, before[i].z) << i;
		EXPECT_EQ(quad[i].u, before[i].u) << i;
		EXPECT_EQ(quad[i].v, before[i].v) << i;
	}
}

TEST(MeshMove, LeavesAWallWithAVertexElsewhereAlone)
{
	std::vector<MeshVertex> quad = { V(0, 0, 0, 0, 1), V(32, 0, 128, 0.5f, 0), V(64, 0, 0, 1, 1) };
	EXPECT_FALSE(ComputeMoveVertices(quad.data(), 3, Wall(0, 0, 64, 0), Wall(10, 0, 74, 0)));
	EXPECT_EQ(quad[0].x, 0);
	EXPECT_EQ(quad[2].x, 64);
	// [Doruk-Aksoy] Off in one axis alone.
	quad[1] = V(0, 1, 0, 0, 0);
	EXPECT_FALSE(ComputeMoveVertices(quad.data(), 3, Wall(0, 0, 64, 0), Wall(10, 0, 74, 0)));
}

TEST(MeshMove, SaysWhichWayAWallFaces)
{
	float x = 7, z = 7;
	EXPECT_FALSE(ComputeWallFacing(Wall(3, 4, 3, 4), x, z));
	EXPECT_EQ(x, 7);
	ASSERT_TRUE(ComputeWallFacing(Wall(0, 0, 30, 40), x, z));
	EXPECT_FLOAT_EQ(x, 0.8f);
	EXPECT_FLOAT_EQ(z, -0.6f);
	EXPECT_TRUE(ComputeSameFacing(x, z, x + 0.0001f, z));
	EXPECT_FALSE(ComputeSameFacing(x, z, x + 0.01f, z));
	EXPECT_FALSE(ComputeSameFacing(x, z, x, z + 0.01f));
}

TEST(MeshMove, FansOutTheSameTrianglesEitherWayRound)
{
	const std::vector<MeshVertex> corners = { V(0, 0, 0, 0, 0), V(0, 64, 0, 0, 1), V(64, 64, 0, 1, 1), V(80, 32, 0, 1, 0.5f), V(64, 0, 0, 1, 0) };
	const int n = int(corners.size());
	std::vector<MeshVertex> up(3 * (n - 2)), down(3 * (n - 2));
	ComputeFanTriangles(corners.data(), n, false, up.data());
	ComputeFanTriangles(corners.data(), n, true, down.data());
	float area[2] = { 0, 0 };
	for (int t = 0; t < n - 2; t++)
	{
		const std::vector<MeshVertex> *const both[2] = { &up, &down };
		for (int k = 0; k < 2; k++)
		{
			const MeshVertex *const p = both[k]->data() + 3 * t;
			area[k] += (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[1].y - p[0].y) * (p[2].x - p[0].x);
		}
		EXPECT_EQ(up[3 * t].x, corners[ComputeFanTriangleVertex(n, t, 0)].x);
		EXPECT_EQ(down[3 * t].x, corners[ComputeFanTriangleVertex(n, t, 2)].x);
	}
	EXPECT_FLOAT_EQ(std::fabs(area[0]), 2 * (64 * 64 + 16 * 32));
	EXPECT_FLOAT_EQ(area[0], -area[1]);
}
