// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/diligentmessage_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] With nothing asked for, an error is all the console shows.
TEST(DiligentMessage, OnlyErrorsShowByDefault)
{
	EXPECT_TRUE(ComputeDiligentMessageShown(DiligentMessage::Error, false, false, false));
	EXPECT_FALSE(ComputeDiligentMessageShown(DiligentMessage::Warning, false, false, false));
	EXPECT_FALSE(ComputeDiligentMessageShown(DiligentMessage::Info, false, false, false));
}

// [Doruk-Aksoy] Warnings show when asked for, and under the validation layer, whose findings come as warnings.
TEST(DiligentMessage, WarningsShowWhenAskedForOrValidating)
{
	EXPECT_TRUE(ComputeDiligentMessageShown(DiligentMessage::Warning, false, true, false));
	EXPECT_TRUE(ComputeDiligentMessageShown(DiligentMessage::Warning, false, false, true));
	EXPECT_FALSE(ComputeDiligentMessageShown(DiligentMessage::Info, false, true, true));
}

// [Doruk-Aksoy] Verbose shows everything.
TEST(DiligentMessage, VerboseShowsEverything)
{
	EXPECT_TRUE(ComputeDiligentMessageShown(DiligentMessage::Warning, true, false, false));
	EXPECT_TRUE(ComputeDiligentMessageShown(DiligentMessage::Info, true, false, false));
}

// [Doruk-Aksoy] The words fuactl's validation reader matches.
TEST(DiligentMessage, EachKindHasItsTag)
{
	EXPECT_STREQ("ERROR", ComputeDiligentMessageTag(DiligentMessage::Error));
	EXPECT_STREQ("warn", ComputeDiligentMessageTag(DiligentMessage::Warning));
	EXPECT_STREQ("info", ComputeDiligentMessageTag(DiligentMessage::Info));
}
