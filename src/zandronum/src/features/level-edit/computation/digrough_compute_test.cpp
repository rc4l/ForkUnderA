// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/digrough_compute.h"
#include "features/level-edit/computation/leveledit_compute.h"

#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::leveledit;

namespace {

Roughness Of(double jagged, int seed = 3, int flags = 0)
{
	Roughness r;
	r.jagged = jagged;
	r.seed = seed;
	r.flags = flags;
	return r;
}

std::vector<double> ReachOf(const std::vector<Point> &points)
{
	std::vector<double> reach;
	for (const Point &p : points)
		reach.push_back(std::hypot(p.x - 100, p.y - 200));
	return reach;
}

} // namespace

TEST(DigRough, KnowsWhatItCanDo)
{
	EXPECT_TRUE(ComputeRoughnessKnown(Roughness()));
	Roughness r = Of(kMostJagged, 0, kRoughFlags);
	r.uneven = 1;
	r.lumps = kMostLumps;
	EXPECT_TRUE(ComputeRoughnessKnown(r));
	EXPECT_FALSE(ComputeRoughnessKnown(Of(-0.1)));
	EXPECT_FALSE(ComputeRoughnessKnown(Of(0.95)));
	EXPECT_FALSE(ComputeRoughnessKnown(Of(0, 0, 1)));
	r.uneven = 1.1;
	EXPECT_FALSE(ComputeRoughnessKnown(r));
	r.uneven = -0.1;
	EXPECT_FALSE(ComputeRoughnessKnown(r));
	r.uneven = 0;
	r.lumps = -1;
	EXPECT_FALSE(ComputeRoughnessKnown(r));
	r.lumps = kMostLumps + 1;
	EXPECT_FALSE(ComputeRoughnessKnown(r));
}

TEST(DigRough, RandomPartsAreSpreadAndStay)
{
	double sum = 0, least = 1, most = 0;
	for (int i = 0; i < 4000; i++)
	{
		const double part = ComputeRandomPart(i / 40 - 50, i % 40);
		sum += part;
		least = std::fmin(least, part);
		most = std::fmax(most, part);
	}
	EXPECT_NEAR(sum / 4000, 0.5, 0.03);
	EXPECT_GE(least, 0);
	EXPECT_LT(least, 0.01);
	EXPECT_LT(most, 1);
	EXPECT_GT(most, 0.99);
	EXPECT_EQ(ComputeRandomPart(7, 3), ComputeRandomPart(7, 3));
	EXPECT_NE(ComputeRandomPart(7, 3), ComputeRandomPart(8, 3));
}

TEST(DigRough, NothingJaggedIsTheRegularPolygon)
{
	const Point at = { 100, 200 };
	const std::vector<Point> even = ComputePolygon(at, 64, 8, 0.3), rough = ComputeRoughPolygon(at, 64, 8, 0.3, Of(0));
	ASSERT_EQ(rough.size(), even.size());
	for (size_t i = 0; i < even.size(); i++)
	{
		EXPECT_EQ(rough[i].x, even[i].x);
		EXPECT_EQ(rough[i].y, even[i].y);
	}
}

// [Doruk-Aksoy] Each corner is within the radius, no nearer than jagged lets it be, and to the left of the one before as the centre sees it.
TEST(DigRough, CornersAreDrawnInAndStillGoRound)
{
	const Point at = { 100, 200 };
	for (int seed = 0; seed < 300; seed++)
	{
		const int corners = 3 + seed % 14, flags = seed % 4 << 11;
		const std::vector<Point> p = ComputeRoughPolygon(at, 64, corners, seed, Of(0.8, seed, flags));
		ASSERT_EQ(int(p.size()), corners);
		for (int i = 0; i < corners; i++)
		{
			const Point &a = p[i], &b = p[(i + 1) % corners];
			const double reach = std::hypot(a.x - at.x, a.y - at.y);
			EXPECT_LE(reach, 64.01);
			EXPECT_GE(reach, 64 * 0.2 - 0.01);
			EXPECT_GT((a.x - at.x) * (b.y - at.y) - (a.y - at.y) * (b.x - at.x), 0) << seed;
		}
	}
}

TEST(DigRough, SpikesReachOutAndSmoothOnesDifferLess)
{
	const Point at = { 100, 200 };
	double plain = 0, smooth = 0;
	for (int seed = 0; seed < 50; seed++)
	{
		const std::vector<double> spikes = ReachOf(ComputeRoughPolygon(at, 64, 12, 0, Of(0.8, seed, kRoughSpikes)));
		const std::vector<double> any = ReachOf(ComputeRoughPolygon(at, 64, 12, 0, Of(0.8, seed))), even = ReachOf(ComputeRoughPolygon(at, 64, 12, 0, Of(0.8, seed, kRoughSmooth)));
		for (int i = 0; i < 12; i++)
		{
			EXPECT_EQ(spikes[i] > 64 * 0.7, i % 2 == 0) << seed << " corner " << i;
			plain += std::fabs(any[i] - any[(i + 1) % 12]);
			smooth += std::fabs(even[i] - even[(i + 1) % 12]);
		}
	}
	EXPECT_LT(smooth, plain * 0.7);
}

TEST(DigRough, LumpsLieInTheHole)
{
	const Point at = { 100, 200 };
	Roughness r = Of(0.5);
	r.lumps = 8;
	EXPECT_TRUE(ComputeLumps(at, 64, r).empty());
	r.uneven = 0.5;
	const std::vector<Lump> lumps = ComputeLumps(at, 64, r);
	ASSERT_EQ(lumps.size(), 8u);
	for (size_t i = 0; i < lumps.size(); i++)
	{
		const Lump &l = lumps[i];
		EXPECT_LE(std::hypot(l.centre.x - at.x, l.centre.y - at.y), 64 * 0.8);
		EXPECT_GE(l.radius, 64 * 0.2);
		EXPECT_LE(l.radius, 64 * 0.45);
		EXPECT_GE(l.corners, 4);
		EXPECT_LE(l.corners, 7);
		EXPECT_GE(std::fabs(l.depth - 1), 0.15);
		EXPECT_LE(std::fabs(l.depth - 1), 0.5);
		EXPECT_EQ(l.depth > 1, i % 2 == 1);
		EXPECT_NE(l.seed, r.seed);
	}
}
