// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polysplit_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <random>

using namespace zx::gamecopy;

TEST(PolySplit, ASegOffThePartitionGoesToItsSideOrIsSplit)
{
	EXPECT_EQ(ComputePolySegSide(false, false, 0, 0, 1), kPolySegFront);
	EXPECT_EQ(ComputePolySegSide(false, false, 1, 1, 0), kPolySegBack);
	EXPECT_EQ(ComputePolySegSide(false, false, 0, 1, 0), kPolySegSplit);
	EXPECT_EQ(ComputePolySegSide(false, false, 1, 0, 1), kPolySegSplit);
}

TEST(PolySplit, ASegWithOneEndOnThePartitionGoesToItsOtherEnd)
{
	EXPECT_EQ(ComputePolySegSide(true, false, 0, 1, 0), kPolySegBack);
	EXPECT_EQ(ComputePolySegSide(false, true, 0, 1, 1), kPolySegFront);
}

TEST(PolySplit, ASegOnThePartitionGoesWithTheCenter)
{
	EXPECT_EQ(ComputePolySegSide(true, true, 0, 0, 1), kPolySegBack);
	EXPECT_EQ(ComputePolySegSide(true, true, 1, 1, 0), kPolySegFront);
}

namespace {

const double kUnit = 65536.0;

PolyBox BoxOf(double x1, double y1, double x2, double y2)
{
	PolyBox b;
	b.Take(x1 * kUnit, y1 * kUnit);
	b.Take(x2 * kUnit, y2 * kUnit);
	return b;
}

// [Doruk-Aksoy] A partition through (nx, ny) along (dx, dy), in map units.
int SideOf(const PolyBox &b, double nx, double ny, double dx, double dy)
{
	return ComputeBoxPartitionSide(b, nx * kUnit, ny * kUnit, dx * kUnit, dy * kUnit, std::hypot(dx, dy) * kUnit, 0.3125);
}

} // namespace

TEST(PolySplit, ABoxClearOfAPartitionSortsWhole)
{
	// [Doruk-Aksoy] North of a partition running east is its back, as R_PointOnSide has it.
	EXPECT_EQ(SideOf(BoxOf(-8, 10, 8, 20), 0, 0, 64, 0), kPolySegBack);
	EXPECT_EQ(SideOf(BoxOf(-8, -20, 8, -10), 0, 0, 64, 0), kPolySegFront);
	EXPECT_EQ(SideOf(BoxOf(10, -8, 20, 8), 0, 0, 0, 64), kPolySegFront);
}

TEST(PolySplit, ABoxAcrossOrOnAPartitionIsSortedSegBySeg)
{
	EXPECT_EQ(SideOf(BoxOf(-8, -10, 8, 10), 0, 0, 64, 0), kPolySegSplit);
	EXPECT_EQ(SideOf(BoxOf(-8, 0, 8, 10), 0, 0, 64, 0), kPolySegSplit);
	EXPECT_EQ(SideOf(BoxOf(-10, 5, -5, 10), 0, 0, 64, 64), kPolySegBack);
	EXPECT_EQ(SideOf(BoxOf(-10, -12, 10, 10), 0, 0, 64, 64), kPolySegSplit);
}

TEST(PolySplit, ABoxNearerThanTheRoundingIsSortedSegBySeg)
{
	PolyBox b;
	b.Take(0, 1);
	b.Take(65536, 2);
	EXPECT_EQ(ComputeBoxPartitionSide(b, 0, 0, 65536, 0, 65536, 0.3125), kPolySegSplit);
}

TEST(PolySplit, NothingInABoxHasNoSide)
{
	EXPECT_EQ(SideOf(PolyBox(), 0, 0, 64, 0), kPolySegSplit);
}

TEST(PolySplit, TheEpsilonWidensThePartition)
{
	const PolyBox b = BoxOf(0, 10, 8, 20);
	EXPECT_EQ(ComputeBoxPartitionSide(b, 0, 0, 64 * kUnit, 0, 64 * kUnit, 9 * kUnit), kPolySegBack);
	EXPECT_EQ(ComputeBoxPartitionSide(b, 0, 0, 64 * kUnit, 0, 64 * kUnit, 11 * kUnit), kPolySegSplit);
}

TEST(PolySplit, ASortedBoxAgreesWithEveryPointInIt)
{
	std::mt19937 rng(7);
	std::uniform_int_distribution<long long> at(-(1ll << 31), 1ll << 31), size(0, 1ll << 24), delta(-(1ll << 26), 1ll << 26);
	int sorted = 0;
	for (int i = 0; i < 20000; i++)
	{
		const long long nx = at(rng), ny = at(rng), dx = delta(rng), dy = delta(rng), x = at(rng), y = at(rng), w = size(rng), h = size(rng);
		PolyBox b;
		b.Take((double)x, (double)y);
		b.Take((double)(x + w), (double)(y + h));
		const int side = ComputeBoxPartitionSide(b, (double)nx, (double)ny, (double)dx, (double)dy, std::hypot((double)dx, (double)dy), 0.3125);
		if (side == kPolySegSplit) continue;
		sorted++;
		for (int c = 0; c < 4; c++)
		{
			const long long px = x + (c & 1 ? w : 0), py = y + (c & 2 ? h : 0);
			ASSERT_EQ(side, (((py - ny) * dx + (nx - px) * dy) >> 32) > 0 ? 1 : 0);
		}
	}
	EXPECT_GT(sorted, 15000);
}
