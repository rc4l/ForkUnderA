// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <cstddef>
#include <gtest/gtest.h>

#include "features/hwrender/computation/heightslab_compute.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace zx::hwrender;

namespace {

struct Corner { float x, y, z, u, v, piece; };

// [Doruk-Aksoy] A wall 100 across and 0 to 90 high, its texture once over it.
const std::vector<Corner> Wall()
{
	const Corner a = { 0, 0, 5, 0, 1, 7 }, b = { 0, 90, 5, 0, 0, 7 }, c = { 100, 90, 5, 1, 0, 7 }, d = { 100, 0, 5, 1, 1, 7 };
	return { a, b, c, a, c, d };
}

double Area(const std::vector<Corner> &v)
{
	double area = 0;
	for (size_t i = 0; i + 2 < v.size(); i += 3)
		area += 0.5 * ((double(v[i + 1].x) - v[i].x) * (v[i + 2].y - v[i].y) - (double(v[i + 2].x) - v[i].x) * (v[i + 1].y - v[i].y));
	return area;
}

const float kFar = 1e30f;

}

TEST(HeightSlab, ThePartsOfAWallAddUpToItEachWithinItsHeights)
{
	const std::vector<Corner> wall = Wall();
	double total = 0;
	const float cuts[4] = { -kFar, 12.f, 30.f, kFar };
	for (int i = 0; i < 3; i++)
	{
		std::vector<Corner> part;
		ComputeHeightSlab(wall.data(), 6, cuts[i], cuts[i + 1], part);
		ASSERT_FALSE(part.empty());
		EXPECT_EQ(0u, part.size() % 3);
		for (const Corner &c : part)
		{
			EXPECT_GE(c.y, cuts[i]);
			EXPECT_LE(c.y, cuts[i + 1]);
			EXPECT_NEAR(c.x / 100.f, c.u, 1e-5f);
			EXPECT_NEAR(1.f - c.y / 90.f, c.v, 1e-5f);
			EXPECT_EQ(5.f, c.z);
			EXPECT_EQ(7.f, c.piece);
		}
		EXPECT_LT(Area(part), 0) << "wound as the wall is";
		total += Area(part);
	}
	EXPECT_NEAR(Area(wall), total, 1e-2);
}

TEST(HeightSlab, AWallWhollyWithinComesBackAsItWas)
{
	const std::vector<Corner> wall = Wall();
	std::vector<Corner> part;
	ComputeHeightSlab(wall.data(), 6, -kFar, kFar, part);
	ASSERT_EQ(wall.size(), part.size());
	for (size_t i = 0; i < part.size(); i++) { EXPECT_EQ(wall[i].x, part[i].x); EXPECT_EQ(wall[i].y, part[i].y); EXPECT_EQ(wall[i].u, part[i].u); }
}

TEST(HeightSlab, AWallOutsideTheHeightsIsNothingAndWhatIsThereIsKept)
{
	const std::vector<Corner> wall = Wall();
	std::vector<Corner> out(1, wall[0]);
	ComputeHeightSlab(wall.data(), 6, 91.f, 120.f, out);
	ComputeHeightSlab(wall.data(), 6, -20.f, -1.f, out);
	EXPECT_EQ(1u, out.size());
}

TEST(HeightSlab, AnEdgeMeetsAHeightAtOnePointFromEitherEnd)
{
	const Corner a = { 0.1f, 3.3f, 7.7f, 0.2f, 0.9f, 1 }, b = { 91.7f, 88.1f, 2.3f, 0.7f, 0.1f, 1 };
	const Corner one = ComputeEdgeAtHeight(a, b, 41.3f), other = ComputeEdgeAtHeight(b, a, 41.3f);
	EXPECT_EQ(one.x, other.x);
	EXPECT_EQ(one.z, other.z);
	EXPECT_EQ(one.u, other.u);
	EXPECT_EQ(one.v, other.v);
	EXPECT_EQ(41.3f, one.y);
}
