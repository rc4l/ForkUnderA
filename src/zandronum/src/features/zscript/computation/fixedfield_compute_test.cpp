// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include <cstdint>
#include <limits>
#include "features/zscript/computation/fixedfield_compute.h"

using zs::ComputeBamFromDegrees;
using zs::ComputeDegreesFromBam;
using zs::ComputeDoubleFromFixed;
using zs::ComputeFixedFromDouble;

TEST(FixedField, FixedReadsAsMapUnits)
{
	EXPECT_EQ(ComputeDoubleFromFixed(65536), 1.0);
	EXPECT_EQ(ComputeDoubleFromFixed(-98304), -1.5);
	EXPECT_EQ(ComputeDoubleFromFixed(1), 1.0 / 65536.0);
	EXPECT_EQ(ComputeDoubleFromFixed(int64_t(1000000) * 65536), 1000000.0);
}

TEST(FixedField, DoublesStoreRoundedToNearestEven)
{
	EXPECT_EQ(ComputeFixedFromDouble(1.0), 65536);
	EXPECT_EQ(ComputeFixedFromDouble(-1.5), -98304);
	EXPECT_EQ(ComputeFixedFromDouble(0.5 / 65536.0), 0);
	EXPECT_EQ(ComputeFixedFromDouble(1.5 / 65536.0), 2);
	EXPECT_EQ(ComputeFixedFromDouble(-0.5 / 65536.0), 0);
	EXPECT_EQ(ComputeFixedFromDouble(-1.5 / 65536.0), -2);
	EXPECT_EQ(ComputeFixedFromDouble(1.0 / 3.0), 21845);
	EXPECT_EQ(ComputeFixedFromDouble(5000000.25), int64_t(5000000) * 65536 + 16384);
}

TEST(FixedField, StoringWhatWasLoadedKeepsTheBits)
{
	for (int64_t raw : { int64_t(0), int64_t(1), int64_t(-1), int64_t(123456789), int64_t(-987654321), int64_t(1) << 46 })
	{
		EXPECT_EQ(ComputeFixedFromDouble(ComputeDoubleFromFixed(raw)), raw) << raw;
	}
}

TEST(FixedField, NaNIsZeroAndOutOfRangeClamps)
{
	EXPECT_EQ(ComputeFixedFromDouble(std::numeric_limits<double>::quiet_NaN()), 0);
	EXPECT_EQ(ComputeFixedFromDouble(std::numeric_limits<double>::infinity()), INT64_MAX);
	EXPECT_EQ(ComputeFixedFromDouble(-std::numeric_limits<double>::infinity()), INT64_MIN);
	EXPECT_EQ(ComputeFixedFromDouble(1e300), INT64_MAX);
	EXPECT_EQ(ComputeFixedFromDouble(-1e300), INT64_MIN);
}

TEST(FixedField, BamReadsAsDegreesOfOneTurn)
{
	EXPECT_EQ(ComputeDegreesFromBam(0), 0.0);
	EXPECT_EQ(ComputeDegreesFromBam(0x40000000u), 90.0);
	EXPECT_EQ(ComputeDegreesFromBam(0x80000000u), 180.0);
	EXPECT_EQ(ComputeDegreesFromBam(0xC0000000u), 270.0);
	EXPECT_LT(ComputeDegreesFromBam(0xFFFFFFFFu), 360.0);
}

TEST(FixedField, DegreesStoreWrappedToOneTurn)
{
	EXPECT_EQ(ComputeBamFromDegrees(90.0), 0x40000000u);
	EXPECT_EQ(ComputeBamFromDegrees(270.0), 0xC0000000u);
	EXPECT_EQ(ComputeBamFromDegrees(-90.0), 0xC0000000u);
	EXPECT_EQ(ComputeBamFromDegrees(360.0), 0u);
	EXPECT_EQ(ComputeBamFromDegrees(-360.0), 0u);
	EXPECT_EQ(ComputeBamFromDegrees(720.0 + 45.0), 0x20000000u);
	EXPECT_EQ(ComputeBamFromDegrees(360.0 * 1000 + 45.0), 0x20000000u);
	EXPECT_EQ(ComputeBamFromDegrees(-360.0 * 1000 - 45.0), 0xE0000000u);
}

TEST(FixedField, DegreesRoundAsTheEngineDoes)
{
	// [rc4l] FLOAT2ANGLE takes the low word of the magic add, which is what a turn of exactly half a unit tests.
	const double unit = 90.0 / 1073741824.0;
	EXPECT_EQ(ComputeBamFromDegrees(0.5 * unit), 0u);
	EXPECT_EQ(ComputeBamFromDegrees(1.5 * unit), 2u);
	EXPECT_EQ(ComputeBamFromDegrees(1.0), uint32_t(zx::ComputeXsRound(1.0 * (1073741824. / 90.), 6755399441055744.0)));
	for (uint32_t bam : { 0u, 1u, 0x12345678u, 0x80000000u, 0xFFFFFFFFu })
	{
		EXPECT_EQ(ComputeBamFromDegrees(ComputeDegreesFromBam(bam)), bam) << bam;
	}
}

TEST(FixedField, NaNAndInfiniteDegreesAreZero)
{
	EXPECT_EQ(ComputeBamFromDegrees(std::numeric_limits<double>::quiet_NaN()), 0u);
	EXPECT_EQ(ComputeBamFromDegrees(std::numeric_limits<double>::infinity()), 0u);
	EXPECT_EQ(ComputeBamFromDegrees(-std::numeric_limits<double>::infinity()), 0u);
}

TEST(FixedField, VectorOpcodesDecodeInTheirOrder)
{
	const int counts[] = { 2, 3, 2, 3 };
	for (int i = 0; i < 4; i++)
	{
		const zs::FixedVectorAccess access = zs::ComputeFixedVectorAccess(i);
		EXPECT_EQ(access.Count, counts[i]) << i;
		EXPECT_EQ(access.Store, i >= 2) << i;
	}
}
