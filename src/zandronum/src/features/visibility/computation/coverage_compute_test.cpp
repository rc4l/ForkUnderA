// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/visibility/computation/coverage_compute.h"

#include <gtest/gtest.h>

#include <cstddef>   // [Doruk-Aksoy] NULL

using namespace zx::visibility;

TEST(Coverage, ANodeIsCoveredWhenAnySubsectorBelowItIs)
{
	// [rc4l] Node 2 is the root over nodes 0 (subsectors 0, 1) and 1 (subsectors 2, 3).
	// [Doruk-Aksoy] Each parent link is its child slot, node * 2 + side.
	const int nodeUp[3] = { 4, 5, -1 };
	const int subUp[4] = { 0, 1, 2, 3 };
	const int last[1] = { 3 };
	unsigned char covered[3] = { 0, 0, 0 };
	ComputeNodeCoverage(nodeUp, subUp, last, 1, covered);
	EXPECT_EQ(covered[0], 0);
	EXPECT_EQ(covered[1], 1);
	EXPECT_EQ(covered[2], 1);
	unsigned char none[3] = { 0, 0, 0 };
	ComputeNodeCoverage(nodeUp, subUp, last, 0, none);
	EXPECT_EQ(none[0] + none[1] + none[2], 0);
	const int first[1] = { 0 };
	unsigned char front[3] = { 0, 0, 0 };
	ComputeNodeCoverage(nodeUp, subUp, first, 1, front);
	EXPECT_EQ(front[0], 1);
	EXPECT_EQ(front[1], 0);
	EXPECT_EQ(front[2], 1);
}

TEST(Coverage, AClimbStopsAtANodeAlreadyMarked)
{
	// [Doruk-Aksoy] Both leaves of node 0 and a repeat: the second climb stops at node 0, and the marks are those of one.
	const int nodeUp[3] = { 4, 5, -1 };
	const int subUp[4] = { 0, 1, 2, 3 };
	const int subs[3] = { 0, 1, 0 };
	unsigned char covered[3] = { 0, 0, 0 };
	ComputeNodeCoverage(nodeUp, subUp, subs, 3, covered);
	EXPECT_EQ(covered[0], 1);
	EXPECT_EQ(covered[1], 0);
	EXPECT_EQ(covered[2], 1);
}

TEST(Coverage, ALevelOfOneSubsectorHasNoNodeToMark)
{
	const int subUp[1] = { -1 };
	const int subs[1] = { 0 };
	unsigned char covered[1] = { 0 };
	ComputeNodeCoverage(NULL, subUp, subs, 1, covered);
	EXPECT_EQ(covered[0], 0);
}
