// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/decorateorder_compute.h"

using zs::ComputeDecoratePassReads;
using zs::DecoratePass;

TEST(DecorateOrder, OnePassReadsEveryLump)
{
	EXPECT_TRUE(ComputeDecoratePassReads(DecoratePass::All, true));
	EXPECT_TRUE(ComputeDecoratePassReads(DecoratePass::All, false));
}

TEST(DecorateOrder, TheEnginesLumpsComeBeforeScriptsAndModsAfter)
{
	EXPECT_TRUE(ComputeDecoratePassReads(DecoratePass::Engine, true));
	EXPECT_FALSE(ComputeDecoratePassReads(DecoratePass::Engine, false));
	EXPECT_FALSE(ComputeDecoratePassReads(DecoratePass::Mods, true));
	EXPECT_TRUE(ComputeDecoratePassReads(DecoratePass::Mods, false));
}
