// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/calltrace_compute.h"

using zs::ComputeTraceElided;
using zs::ComputeTraceRow;
using zs::TraceRow;

TEST(CallTrace, AShortTraceListsEveryFrame)
{
	const int total = zs::TraceHeadFrames + zs::TraceTailFrames + 1;
	EXPECT_EQ(ComputeTraceElided(total), 0);
	for (int i = 0; i < total; i++) EXPECT_EQ(ComputeTraceRow(i, total), TraceRow::Frame) << i;
}

TEST(CallTrace, ALongTraceKeepsItsEndsAndCountsTheMiddleOnce)
{
	const int total = 1000;
	EXPECT_EQ(ComputeTraceElided(total), total - zs::TraceHeadFrames - zs::TraceTailFrames);
	EXPECT_EQ(ComputeTraceRow(0, total), TraceRow::Frame);
	EXPECT_EQ(ComputeTraceRow(zs::TraceHeadFrames - 1, total), TraceRow::Frame);
	EXPECT_EQ(ComputeTraceRow(zs::TraceHeadFrames, total), TraceRow::Elided);
	EXPECT_EQ(ComputeTraceRow(zs::TraceHeadFrames + 1, total), TraceRow::Skipped);
	EXPECT_EQ(ComputeTraceRow(total - zs::TraceTailFrames - 1, total), TraceRow::Skipped);
	EXPECT_EQ(ComputeTraceRow(total - zs::TraceTailFrames, total), TraceRow::Frame);
	EXPECT_EQ(ComputeTraceRow(total - 1, total), TraceRow::Frame);
}

TEST(CallTrace, ASingleFrameMiddleIsListedNotElided)
{
	const int total = zs::TraceHeadFrames + zs::TraceTailFrames + 2;
	EXPECT_EQ(ComputeTraceElided(total), 2);
	EXPECT_EQ(ComputeTraceRow(zs::TraceHeadFrames, total), TraceRow::Elided);
	EXPECT_EQ(ComputeTraceRow(zs::TraceHeadFrames + 1, total), TraceRow::Skipped);
}
