// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/lineblock_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

namespace {
LineBlockInput Open() { return LineBlockInput{}; }
}

TEST(LineBlock, AnOpenLineBlocksNothing)
{
	EXPECT_FALSE(ComputeLineBlocks(Open()));
}

TEST(LineBlock, ABlockingLineBlocksEveryone)
{
	LineBlockInput in = Open();
	in.lineBlocksAll = true;
	in.passesMonsterLines = true;
	EXPECT_TRUE(ComputeLineBlocks(in));
}

TEST(LineBlock, MonsterLinesSpareThoseThatPassThem)
{
	LineBlockInput in = Open();
	in.lineBlocksMonsters = true;
	EXPECT_TRUE(ComputeLineBlocks(in));
	in.passesMonsterLines = true;
	EXPECT_FALSE(ComputeLineBlocks(in));
}

// [Doruk-Aksoy] MBF21's land-monster line, which a polyobject's push ignored before.
TEST(LineBlock, LandMonsterLinesSpareFloatersAndThoseThatPass)
{
	LineBlockInput in = Open();
	in.lineBlocksLandMonsters = true;
	EXPECT_TRUE(ComputeLineBlocks(in));
	in.floats = true;
	EXPECT_FALSE(ComputeLineBlocks(in));
	in.floats = false;
	in.passesMonsterLines = true;
	EXPECT_FALSE(ComputeLineBlocks(in));
}

// [Doruk-Aksoy] BLOCKASPLAYER, which no line check of ours read before.
TEST(LineBlock, PlayerLinesBlockPlayersAndThoseBlockedAsOne)
{
	LineBlockInput in = Open();
	in.lineBlocksPlayers = true;
	EXPECT_FALSE(ComputeLineBlocks(in));
	in.blockedAsPlayer = true;
	EXPECT_TRUE(ComputeLineBlocks(in));
}

// [Doruk-Aksoy] Floater lines, which sliding ignored before.
TEST(LineBlock, FloaterLinesBlockFloatersOnly)
{
	LineBlockInput in = Open();
	in.lineBlocksFloaters = true;
	EXPECT_FALSE(ComputeLineBlocks(in));
	in.floats = true;
	EXPECT_TRUE(ComputeLineBlocks(in));
}
