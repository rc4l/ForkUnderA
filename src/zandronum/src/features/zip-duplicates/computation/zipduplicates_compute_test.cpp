// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/zip-duplicates/computation/zipduplicates_compute.h"

#include <gtest/gtest.h>

using namespace zx::zipduplicates;

TEST(ZipDuplicates, ANameMetTwiceInOneRunRepeats)
{
	DirectoryRun run;
	EXPECT_FALSE(ComputeRepeatInRun(run, "sprites", "sprites/troo.png"));
	EXPECT_FALSE(ComputeRepeatInRun(run, "sprites", "sprites/poss.png"));
	EXPECT_TRUE(ComputeRepeatInRun(run, "sprites", "sprites/troo.png"));
	EXPECT_TRUE(ComputeRepeatInRun(run, "sprites", "sprites/troo.png"));
}

TEST(ZipDuplicates, AnotherDirectoryStartsANewRun)
{
	DirectoryRun run;
	EXPECT_FALSE(ComputeRepeatInRun(run, "sprites", "sprites/troo.png"));
	EXPECT_FALSE(ComputeRepeatInRun(run, "textures", "textures/wall.png"));
	// [Doruk-Aksoy] Back in a directory met before, as [AK]'s check only looks within one run.
	EXPECT_FALSE(ComputeRepeatInRun(run, "sprites", "sprites/troo.png"));
	EXPECT_TRUE(ComputeRepeatInRun(run, "sprites", "sprites/troo.png"));
}

TEST(ZipDuplicates, AnEmptyDirectoryNeverRepeats)
{
	// [Doruk-Aksoy] A name led by '/', whose directory reads as empty, clears the list each time in [AK]'s check.
	DirectoryRun run;
	EXPECT_FALSE(ComputeRepeatInRun(run, "", "/a"));
	EXPECT_FALSE(ComputeRepeatInRun(run, "", "/a"));
}
