// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/slope-walk/computation/slopewalk_compute.h"

using namespace zx::slopewalk;

namespace {

int64_t Fix(double v) { return (int64_t)(v * 65536); }

// [Doruk-Aksoy] The plane rising 192 over 256 units east that slopewalk's demons climb.
const int64_t A = Fix(-0.6), B = 0, C = Fix(0.8);

}

TEST(SlopeWalk, ADriftDownTheSlopeIsStillWalking)
{
	// [Doruk-Aksoy] A demon left hanging in the trace: 0.0413 up, drifting 0.0608 west, 2 a tic of gravity on it.
	EXPECT_TRUE(ComputeDriftedOff(Fix(0.0413), Fix(-0.0608), Fix(0.0251), Fix(-2), A, B, C));
	EXPECT_TRUE(ComputeDriftedOff(Fix(3), Fix(-4), 0, 0, A, B, C));
	EXPECT_TRUE(ComputeDriftedOff(Fix(3), Fix(-4), 0, 0, -A, B, -C));
}

TEST(SlopeWalk, RoundingIsForgivenButNoMore)
{
	EXPECT_TRUE(ComputeDriftedOff(kDropSlack, 0, 0, 0, A, B, C));
	EXPECT_FALSE(ComputeDriftedOff(kDropSlack + 1, 0, 0, 0, A, B, C));
}

TEST(SlopeWalk, AFallIsNot)
{
	EXPECT_FALSE(ComputeDriftedOff(Fix(3.1), Fix(-4), 0, 0, A, B, C));
	EXPECT_FALSE(ComputeDriftedOff(Fix(1), Fix(-4), 0, Fix(2), A, B, C));
	EXPECT_FALSE(ComputeDriftedOff(0, Fix(-4), 0, 0, A, B, C));
	EXPECT_FALSE(ComputeDriftedOff(Fix(1), Fix(-4), 0, 0, 0, 0, Fix(1)));
	EXPECT_FALSE(ComputeDriftedOff(Fix(1), Fix(-4), 0, 0, A, B, 0));
}
