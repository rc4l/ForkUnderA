// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/slider-mouse-step/computation/slidermousestep_compute.h"

#include <gtest/gtest.h>

using namespace zx::slidermousestep;

TEST(SliderMouseStep, NoStepLeavesTheDraggedValueAlone)
{
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.528, 0, 1, 0), 0.528);
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.528, 0, 1, -1), 0.528);
	EXPECT_EQ(ComputeSliderMouseValueInt(47, 0, 200, 0), 47);
}

TEST(SliderMouseStep, LandsOnTheNearestMultiple)
{
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.528, 0, 1, 0.025), 0.525);
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.54, 0, 1, 0.025), 0.55);
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(-0.33, -0.8, 0.8, 0.25), -0.25);
	EXPECT_EQ(ComputeSliderMouseValueInt(47, 0, 200, 5), 45);
	EXPECT_EQ(ComputeSliderMouseValueInt(48, 0, 200, 5), 50);
	EXPECT_EQ(ComputeSliderMouseValueInt(-7, -10, 10, 5), -5);
}

TEST(SliderMouseStep, BothEndsAreStopsWhateverTheStep)
{
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.25, 0.25, 4, 0.1), 0.25);
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.29, 0.25, 4, 0.1), 0.3);
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.97, 0, 0.97, 0.1), 0.97);
	EXPECT_EQ(ComputeSliderMouseValueInt(255, 0, 255, 16), 255);
	EXPECT_EQ(ComputeSliderMouseValueInt(250, 0, 255, 16), 255);
	EXPECT_EQ(ComputeSliderMouseValueInt(1, 1, 255, 5), 1);
}

TEST(SliderMouseStep, AStepWiderThanTheRangeLeavesTheEnds)
{
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.3, 0, 1, 5), 0);
	EXPECT_DOUBLE_EQ(ComputeSliderMouseValue(0.8, 0, 1, 5), 1);
}

// [rc4l] Every pixel of a drag gives a stop in range and never goes back, so the thumb follows the pointer.
TEST(SliderMouseStep, ADragAcrossTheSliderOnlyGoesForward)
{
	const struct { double min, max, step; } sliders[] = { { 0, 1, 0.025 }, { 0.5, 2.5, 0.05 }, { -0.8, 0.8, 0.025 }, { 0.25, 1, 0.0625 }, { 5, 179, 0.5 } };
	for (const auto &s : sliders)
	{
		double last = s.min;
		for (int px = 0; px <= 320; px++)
		{
			const double v = ComputeSliderMouseValue(s.min + px * (s.max - s.min) / 320, s.min, s.max, s.step);
			EXPECT_GE(v, last);
			EXPECT_LE(v, s.max);
			last = v;
		}
		EXPECT_DOUBLE_EQ(last, s.max);
	}
}
