// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/message-box/computation/messagebox_compute.h"

#include <gtest/gtest.h>

#include <climits>

namespace
{

// [Doruk-Aksoy] A 1024x640 screen at three pixels a virtual pixel, the options at virtual x 140..190 from y 120, rows 9 high.
int OptionAt(int vx, int vy, int top = 120)
{
	return zx::ComputeMessageBoxOption((vx - 160) * 3 + 512, (vy - 100) * 3 + 320, 1024, 640, 3, 3, 140, 190, top, 9);
}

} // namespace

TEST(MessageBox, YesIsTheFirstRowAndNoTheSecond)
{
	EXPECT_EQ(0, OptionAt(165, 120));
	EXPECT_EQ(0, OptionAt(165, 128));
	EXPECT_EQ(1, OptionAt(165, 129));
	EXPECT_EQ(1, OptionAt(165, 137));
}

TEST(MessageBox, OffTheOptionsIsNeither)
{
	EXPECT_EQ(-1, OptionAt(165, 119));
	EXPECT_EQ(-1, OptionAt(165, 138));
	EXPECT_EQ(-1, OptionAt(139, 125));
	EXPECT_EQ(-1, OptionAt(191, 125));
	EXPECT_EQ(0, OptionAt(140, 125));
	EXPECT_EQ(0, OptionAt(190, 125));
}

// [Doruk-Aksoy] The screen's centre, where a grabbed pointer is put back, lies in the message above the options.
TEST(MessageBox, TheScreenCentreIsNeither)
{
	EXPECT_EQ(-1, zx::ComputeMessageBoxOption(512, 320, 1024, 640, 3, 3, 140, 190, 120, 9));
}

// [Doruk-Aksoy] Before the prompt is first drawn its options have no place, so no point is on them.
TEST(MessageBox, UndrawnOptionsAreNowhere)
{
	EXPECT_EQ(-1, OptionAt(165, 120, INT_MIN));
	EXPECT_EQ(-1, OptionAt(165, -1000, INT_MIN));
}

TEST(MessageBox, OffTheOptionsTheHighlightStaysAndNothingIsAnswered)
{
	const zx::MessageBoxPointer yes = zx::ComputeMessageBoxPointer(-1, 0, false);
	EXPECT_EQ(0, yes.selection);
	EXPECT_EQ(-1, yes.answer);
	const zx::MessageBoxPointer no = zx::ComputeMessageBoxPointer(-1, 1, true);
	EXPECT_EQ(1, no.selection);
	EXPECT_EQ(-1, no.answer);
}

TEST(MessageBox, OverAnOptionItIsHighlightedAndAReleaseAnswersIt)
{
	const zx::MessageBoxPointer over = zx::ComputeMessageBoxPointer(1, 0, false);
	EXPECT_EQ(1, over.selection);
	EXPECT_EQ(-1, over.answer);
	const zx::MessageBoxPointer yes = zx::ComputeMessageBoxPointer(0, 1, true);
	EXPECT_EQ(0, yes.selection);
	EXPECT_EQ(1, yes.answer);
	const zx::MessageBoxPointer no = zx::ComputeMessageBoxPointer(1, 0, true);
	EXPECT_EQ(1, no.selection);
	EXPECT_EQ(0, no.answer);
}
