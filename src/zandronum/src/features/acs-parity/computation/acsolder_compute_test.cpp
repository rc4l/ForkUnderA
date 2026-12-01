// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstdint>

#include "features/acs-parity/computation/acsolder_compute.h"

using namespace zx::acsparity;

namespace {

constexpr int32_t kOne = 0x10000;

TEST(AcsOlderCompute, FixedDivDividesInRange)
{
	EXPECT_EQ(kOne / 2, ComputeAcsFixedDiv(kOne, 2 * kOne));
	EXPECT_EQ(-3 * kOne / 2, ComputeAcsFixedDiv(-3 * kOne, 2 * kOne));
	EXPECT_EQ(3 * kOne / 2, ComputeAcsFixedDiv(-3 * kOne, -2 * kOne));
	// [Doruk-Aksoy] The largest dividend that still fits beside a divisor of one.
	EXPECT_EQ(0x7FFF0000, ComputeAcsFixedDiv(0x7FFF0000, kOne));
}

TEST(AcsOlderCompute, FixedDivClampsPastThirtyTwoBits)
{
	// [Doruk-Aksoy] 32767 / 0.5 is 65534, which a 48.16 quotient cut to 32 bits made negative.
	EXPECT_EQ(INT32_MAX, ComputeAcsFixedDiv(0x7FFF0000, kOne / 2));
	EXPECT_EQ(INT32_MIN, ComputeAcsFixedDiv(-0x7FFF0000, kOne / 2));
	EXPECT_EQ(INT32_MIN, ComputeAcsFixedDiv(INT32_MIN, kOne));
}

TEST(AcsOlderCompute, FixedDivByZeroClampsBySign)
{
	EXPECT_EQ(INT32_MAX, ComputeAcsFixedDiv(kOne, 0));
	EXPECT_EQ(INT32_MIN, ComputeAcsFixedDiv(-kOne, 0));
	EXPECT_EQ(INT32_MAX, ComputeAcsFixedDiv(0, 0));
}

TEST(AcsOlderCompute, SinAndCosAtTheQuarters)
{
	EXPECT_EQ(0, ComputeAcsSin(0));
	EXPECT_EQ(kOne, ComputeAcsSin(16384));
	EXPECT_EQ(0, ComputeAcsSin(32768));
	EXPECT_EQ(-kOne, ComputeAcsSin(49152));
	EXPECT_EQ(kOne, ComputeAcsCos(0));
	EXPECT_EQ(0, ComputeAcsCos(16384));
	EXPECT_EQ(-kOne, ComputeAcsCos(32768));
	EXPECT_EQ(kOne, ComputeAcsCos(65536));
}

TEST(AcsOlderCompute, SinAndCosAreExactBetweenTableSteps)
{
	// [Doruk-Aksoy] sin(2pi/65536) is 6.28 / 65536; the 8192-entry table answered 25 here.
	EXPECT_EQ(6, ComputeAcsSin(1));
	EXPECT_EQ(-6, ComputeAcsSin(-1));
	EXPECT_EQ(46341, ComputeAcsSin(8192));
	EXPECT_EQ(46341, ComputeAcsCos(8192));
	EXPECT_EQ(kOne, ComputeAcsCos(1));
}

TEST(AcsOlderCompute, VectorAngleQuadrants)
{
	EXPECT_EQ(0, ComputeAcsVectorAngle(kOne, 0));
	EXPECT_EQ(8192, ComputeAcsVectorAngle(kOne, kOne));
	EXPECT_EQ(16384, ComputeAcsVectorAngle(0, kOne));
	EXPECT_EQ(32768, ComputeAcsVectorAngle(-kOne, 0));
	EXPECT_EQ(40960, ComputeAcsVectorAngle(-kOne, -kOne));
	EXPECT_EQ(49152, ComputeAcsVectorAngle(0, -kOne));
	EXPECT_EQ(0, ComputeAcsVectorAngle(0, 0));
}

TEST(AcsOlderCompute, VectorAngleTruncatesTheQ16)
{
	// [Doruk-Aksoy] atan2(1, 1000) is 10.43 ACS units, and just below the x axis normalises near a full turn.
	EXPECT_EQ(10, ComputeAcsVectorAngle(1000, 1));
	EXPECT_EQ(65525, ComputeAcsVectorAngle(1000, -1));
}

TEST(AcsOlderCompute, WholeUnitsTruncateTowardZero)
{
	EXPECT_EQ(1, ComputeAcsWholeUnits(3 * kOne / 2));
	EXPECT_EQ(-1, ComputeAcsWholeUnits(-3 * kOne / 2));
	EXPECT_EQ(-1, ComputeAcsWholeUnits(-kOne));
	EXPECT_EQ(0, ComputeAcsWholeUnits(-1));
	EXPECT_EQ(40000, ComputeAcsWholeUnits(static_cast<int64_t>(40000) * kOne));
}

TEST(AcsOlderCompute, LineRepeatFlags)
{
	const uint32_t bit = 0x200;
	EXPECT_EQ(0x201u, ComputeLineRepeatFlags(0x1, 1, bit));
	EXPECT_EQ(0x1u, ComputeLineRepeatFlags(0x201, 0, bit));
	EXPECT_EQ(0x201u, ComputeLineRepeatFlags(0x201, -1, bit));
	EXPECT_EQ(0x1u, ComputeLineRepeatFlags(0x1, -1, bit));
}

} // namespace
