// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>

#include "features/warp/computation/warp_compute.h"

using namespace zx::warp;

namespace {

const double kQuarter = std::acos(-1.0) / 2;

TEST(WarpCompute, RelativeOffsetTurnsWithTheAngleAndYPointsRight)
{
	const WarpPlan ahead = ComputeWarpPlan(64, 16, 8, 0, 0, 56, 20, 0, 0);
	EXPECT_DOUBLE_EQ(64, ahead.dx);
	EXPECT_DOUBLE_EQ(-16, ahead.dy);
	EXPECT_DOUBLE_EQ(8, ahead.dz);
	EXPECT_FALSE(ahead.absolute);
	EXPECT_FALSE(ahead.toFloor);
	const WarpPlan turned = ComputeWarpPlan(64, 16, 0, kQuarter, 0, 56, 20, 0, 0);
	EXPECT_NEAR(16, turned.dx, 1e-9);
	EXPECT_NEAR(64, turned.dy, 1e-9);
}

TEST(WarpCompute, AbsoluteOffsetAndPositionKeepTheirAxes)
{
	const WarpPlan offset = ComputeWarpPlan(64, 16, 0, kQuarter, kAbsoluteOffset, 56, 20, 0, 0);
	EXPECT_DOUBLE_EQ(64, offset.dx);
	EXPECT_DOUBLE_EQ(16, offset.dy);
	const WarpPlan position = ComputeWarpPlan(300, 200, 40, kQuarter, kAbsolutePosition | kToFloor, 56, 20, 0, 0);
	EXPECT_DOUBLE_EQ(300, position.dx);
	EXPECT_DOUBLE_EQ(200, position.dy);
	EXPECT_DOUBLE_EQ(40, position.dz);
	EXPECT_TRUE(position.absolute);
	EXPECT_TRUE(position.toFloor);
}

TEST(WarpCompute, RadiusAndHeightOffsetsScaleByTheReference)
{
	// [Doruk-Aksoy] Two radii ahead along the angle and half the height up, in either mode.
	const WarpPlan relative = ComputeWarpPlan(0, 0, 8, 0, 0, 56, 20, 0.5, 2);
	EXPECT_DOUBLE_EQ(40, relative.dx);
	EXPECT_DOUBLE_EQ(0, relative.dy);
	EXPECT_DOUBLE_EQ(36, relative.dz);
	const WarpPlan absolute = ComputeWarpPlan(100, 100, 0, kQuarter, kAbsolutePosition, 56, 20, 0, 2);
	EXPECT_NEAR(100, absolute.dx, 1e-9);
	EXPECT_NEAR(140, absolute.dy, 1e-9);
}

TEST(WarpCompute, AngleAddsTheCallersOrTheReferences)
{
	EXPECT_EQ(0x50000000u, ComputeWarpAngle(0x10000000u, 0x20000000u, 0x40000000u, 0));
	EXPECT_EQ(0x30000000u, ComputeWarpAngle(0x10000000u, 0x20000000u, 0x40000000u, kUseCallerAngle));
	EXPECT_EQ(0x10000000u, ComputeWarpAngle(0x10000000u, 0x20000000u, 0x40000000u, kAbsoluteAngle));
	EXPECT_EQ(0x00000000u, ComputeWarpAngle(0xC0000000u, 0x0u, 0x40000000u, 0));
}

TEST(WarpCompute, InterpolationClearsUnlessAsked)
{
	EXPECT_EQ(kClearPrevious, ComputeWarpInterpolation(0));
	EXPECT_EQ(kKeepPrevious, ComputeWarpInterpolation(kInterpolate));
	EXPECT_EQ(kMoveWithWarp, ComputeWarpInterpolation(kWarpInterpolation | kInterpolate));
	EXPECT_EQ(kCopyReference, ComputeWarpInterpolation(kCopyInterpolation));
}

TEST(WarpCompute, RawRoundsToNearest)
{
	EXPECT_EQ(65536, ComputeWarpRaw(1.0));
	EXPECT_EQ(-98304, ComputeWarpRaw(-1.5));
	EXPECT_EQ(1, ComputeWarpRaw(1.0 / 65536 * 0.6));
	EXPECT_EQ(static_cast<int64_t>(40000) * 65536, ComputeWarpRaw(40000.0));
}

} // namespace
