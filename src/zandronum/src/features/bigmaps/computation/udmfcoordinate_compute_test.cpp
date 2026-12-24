// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>
#include <limits>
#include "features/bigmaps/computation/udmfcoordinate_compute.h"

using namespace zx::bigmaps;

TEST(UdmfCoordinateCompute, EverythingSixteenSixteenHoldsFits)
{
	EXPECT_TRUE(ComputeUdmfCoordinateFits(0.0));
	EXPECT_TRUE(ComputeUdmfCoordinateFits(-32768.0));
	EXPECT_TRUE(ComputeUdmfCoordinateFits(32767.0));
	EXPECT_TRUE(ComputeUdmfCoordinateFits(32767.0 + 65535.0 / 65536.0));
}

// [Doruk-Aksoy] Kaori's room at x 40,176 loaded at -25,360, laid over the rest of the map.
TEST(UdmfCoordinateCompute, PastEitherEndIsRefused)
{
	EXPECT_FALSE(ComputeUdmfCoordinateFits(40176.0));
	EXPECT_FALSE(ComputeUdmfCoordinateFits(32768.0));
	EXPECT_FALSE(ComputeUdmfCoordinateFits(-32768.0 - 1.0 / 65536.0));
	EXPECT_FALSE(ComputeUdmfCoordinateFits(-1e12));
}

TEST(UdmfCoordinateCompute, NotANumberIsRefused)
{
	EXPECT_FALSE(ComputeUdmfCoordinateFits(std::numeric_limits<double>::quiet_NaN()));
	EXPECT_FALSE(ComputeUdmfCoordinateFits(std::numeric_limits<double>::infinity()));
}
