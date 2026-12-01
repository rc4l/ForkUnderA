// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "menu/optionindent_compute.h"

using zx::ComputeOptionMenuIndent;

TEST(OptionMenuIndent, LabelsThatFitHalfTheScreenEndAtItsMiddle)
{
	// [rc4l] 1920 wide at scale 4 is 480 clean pixels, so labels up to 200 wide with their margin stay left of the middle.
	EXPECT_EQ(960, ComputeOptionMenuIndent(200, 1920, 480, 4));
	EXPECT_EQ(960, ComputeOptionMenuIndent(120, 1920, 480, 4));
}

TEST(OptionMenuIndent, WiderLabelsMoveItRightOnlyByWhatTheyNeedBeyondHalf)
{
	// [rc4l] Eviternity II's SMALLFNT makes Display Options' labels 255 wide: 55 past half, where the old (indent - 160) rule moved it 95.
	EXPECT_EQ(960 + 55 * 4, ComputeOptionMenuIndent(255, 1920, 480, 4));
	EXPECT_EQ(321, ComputeOptionMenuIndent(281, 640, 640, 1));
}

TEST(OptionMenuIndent, LabelsWiderThanTheScreenLeaveFortyCleanPixelsForValues)
{
	EXPECT_EQ(1920 - 40 * 4, ComputeOptionMenuIndent(500, 1920, 480, 4));
}
