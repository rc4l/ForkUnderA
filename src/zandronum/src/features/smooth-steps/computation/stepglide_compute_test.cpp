// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smooth-steps/computation/stepglide_compute.h"

#include <cstdint>

#include <gtest/gtest.h>

using namespace zx::smoothsteps;

namespace {

const int64_t U = 65536;

// [Doruk-Aksoy] Where along x a monster standing at x is drawn as a tic begins and ends, with nothing left of its step at x itself.
void DrawnX(const StepGlide &glide, int64_t x, int tic, int64_t &begin, int64_t &end)
{
	GlideOffset b = {}, e = {};
	if (!ComputeGlideOffsets(glide, tic, b, e))
		b = e = {};
	begin = x + b.x;
	end = x + e.x;
}

StepGlide StepX(const StepGlide &last, int64_t from, int64_t to, int tic, int tics)
{
	const int64_t a[3] = { from, 0, 0 }, b[3] = { to, 0, 0 };
	return ComputeStepGlide(last, a, a, b, tic, tics);
}

} // namespace

TEST(SmoothSteps, AStepLastsItsStateTimesItsLength)
{
	EXPECT_EQ(3, ComputeGlideTics(3, 1));
	EXPECT_EQ(6, ComputeGlideTics(3, 2));
	EXPECT_EQ(1, ComputeGlideTics(0, 0));
	EXPECT_EQ(1, ComputeGlideTics(-1, 1));
	EXPECT_EQ(kMostGlideTics, ComputeGlideTics(35, 1));
}

TEST(SmoothSteps, AStepIsDrawnEvenlyOverItsTics)
{
	const StepGlide glide = StepX(StepGlide(), 0, 9 * U, 100, 3);
	int64_t begin, end;
	for (int k = 0; k < 3; k++)
	{
		DrawnX(glide, 9 * U, 100 + k, begin, end);
		EXPECT_EQ(3 * U * k, begin);
		EXPECT_EQ(3 * U * (k + 1), end);
	}
	GlideOffset b, e;
	EXPECT_FALSE(ComputeGlideOffsets(glide, 103, b, e));
	EXPECT_FALSE(ComputeGlideOffsets(glide, 99, b, e));
	EXPECT_FALSE(ComputeGlideOffsets(StepGlide(), 0, b, e));
}

TEST(SmoothSteps, AWalkIsOneUnbrokenLine)
{
	StepGlide glide = {};
	int64_t x = 0, last = 0;
	for (int tic = 0; tic < 30; tic++)
	{
		if (tic % 3 == 0)
		{
			glide = StepX(glide, x, x + 6 * U, tic, 3);
			x += 6 * U;
		}
		int64_t begin, end;
		DrawnX(glide, x, tic, begin, end);
		EXPECT_EQ(last, begin);
		EXPECT_EQ(2 * U, end - begin);
		last = end;
	}
	EXPECT_EQ(x, last);
}

TEST(SmoothSteps, AnEarlyStepGoesOnFromWhereItWasDrawn)
{
	// [Doruk-Aksoy] Two of four tics in, it is drawn half way to 8 when it steps on to 16.
	const StepGlide first = StepX(StepGlide(), 0, 8 * U, 10, 4), second = StepX(first, 8 * U, 16 * U, 12, 4);
	int64_t begin, end;
	DrawnX(second, 16 * U, 12, begin, end);
	EXPECT_EQ(4 * U, begin);
	EXPECT_EQ(7 * U, end);
	DrawnX(second, 16 * U, 15, begin, end);
	EXPECT_EQ(16 * U, end);
}

TEST(SmoothSteps, TwoStepsInOneTicAreDrawnAsOne)
{
	const StepGlide first = StepX(StepGlide(), 0, 8 * U, 10, 4);
	const int64_t ticStart[3] = { 0, 0, 0 }, from[3] = { 8 * U, 0, 0 }, to[3] = { 8 * U, 8 * U, 2 * U };
	const StepGlide both = ComputeStepGlide(first, ticStart, from, to, 10, 4);
	EXPECT_EQ(-8 * U, both.x);
	EXPECT_EQ(-8 * U, both.y);
	EXPECT_EQ(-2 * U, both.z);
	EXPECT_EQ(10, both.start);
	EXPECT_EQ(4, both.tics);
}

TEST(SmoothSteps, AJumpTooLongToKeepIsNotDrawnOut)
{
	EXPECT_EQ(0, StepX(StepGlide(), 0, 40000 * U, 5, 3).tics);
	EXPECT_EQ(0, StepX(StepGlide(), 40000 * U, 0, 5, 3).tics);
}

namespace {

const uint32_t DEG = 11930465;

// [Doruk-Aksoy] The facing a monster turned to is drawn at as a tic begins and ends.
void DrawnTurn(const TurnGlide &glide, uint32_t facing, int tic, uint32_t &begin, uint32_t &end)
{
	int32_t b = 0, e = 0;
	if (!ComputeTurnOffsets(glide, tic, b, e))
		b = e = 0;
	begin = facing + (uint32_t)b;
	end = facing + (uint32_t)e;
}

} // namespace

TEST(SmoothSteps, ATurnIsDrawnEvenlyOverItsTics)
{
	const TurnGlide glide = ComputeTurnGlide(TurnGlide(), 10 * DEG, 10 * DEG, 50 * DEG, 100, 4);
	uint32_t begin, end;
	for (int k = 0; k < 4; k++)
	{
		DrawnTurn(glide, 50 * DEG, 100 + k, begin, end);
		EXPECT_EQ((10 + 10 * k) * DEG, begin);
		EXPECT_EQ((20 + 10 * k) * DEG, end);
	}
	int32_t b, e;
	EXPECT_FALSE(ComputeTurnOffsets(glide, 104, b, e));
	EXPECT_FALSE(ComputeTurnOffsets(glide, 99, b, e));
}

TEST(SmoothSteps, ATurnGoesTheShortWayAndForSoManyTicsAtMost)
{
	const TurnGlide glide = ComputeTurnGlide(TurnGlide(), 0u - 10 * DEG, 0u - 10 * DEG, 10 * DEG, 5, 40);
	EXPECT_EQ(-20 * (int32_t)DEG, glide.off);
	EXPECT_EQ(kMostTurnTics, glide.tics);
	EXPECT_EQ(1, ComputeTurnGlide(TurnGlide(), 0, 0, DEG, 5, -1).tics);
}

TEST(SmoothSteps, ATurnCutShortGoesOnFromWhereItIsDrawn)
{
	const TurnGlide first = ComputeTurnGlide(TurnGlide(), 0, 0, 40 * DEG, 100, 4);
	// [Doruk-Aksoy] Two tics in it is drawn at 20 degrees, where the next turn takes over.
	const TurnGlide next = ComputeTurnGlide(first, 40 * DEG, 40 * DEG, 60 * DEG, 102, 4);
	uint32_t begin, end;
	DrawnTurn(next, 60 * DEG, 102, begin, end);
	EXPECT_EQ(20 * DEG, begin);
	EXPECT_EQ(30 * DEG, end);
}

TEST(SmoothSteps, ASecondTurnInATicStartsWhereTheFirstDid)
{
	const TurnGlide first = ComputeTurnGlide(TurnGlide(), 0, 0, 20 * DEG, 100, 4);
	const TurnGlide both = ComputeTurnGlide(first, 0, 20 * DEG, 40 * DEG, 100, 4);
	uint32_t begin, end;
	DrawnTurn(both, 40 * DEG, 100, begin, end);
	EXPECT_EQ(0u, begin);
	EXPECT_EQ(10 * DEG, end);
}
