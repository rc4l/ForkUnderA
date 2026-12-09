// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/skirmish-levels/computation/skirmishlevels_compute.h"

#include <gtest/gtest.h>

using namespace zx::skirmishlevels;

TEST(SkirmishLevels, AMapWithNoLumpIsAbsent)
{
	// [Doruk-Aksoy] The BFG edition's MAPINFO naming No Rest for the Living's maps without them.
	EXPECT_EQ(ComputeMapPresence(false, -1, -1, -1), MapPresence::Absent);
}

TEST(SkirmishLevels, AMapInAWadIsOpened)
{
	EXPECT_EQ(ComputeMapPresence(false, 12, -1, -1), MapPresence::Open);
	// [Doruk-Aksoy] Loaded after a pk3's file of the same name, so P_OpenMapData reads it.
	EXPECT_EQ(ComputeMapPresence(false, 900, 40, 30), MapPresence::Open);
}

TEST(SkirmishLevels, APk3sMapFileIsThereByItsLump)
{
	EXPECT_EQ(ComputeMapPresence(false, -1, 40, -1), MapPresence::Present);
	EXPECT_EQ(ComputeMapPresence(false, -1, -1, 41), MapPresence::Present);
	// [Doruk-Aksoy] A WAD's lump of that name loaded before the pk3 loses to its file, as in P_OpenMapData.
	EXPECT_EQ(ComputeMapPresence(false, 12, 40, -1), MapPresence::Present);
	EXPECT_EQ(ComputeMapPresence(false, 12, -1, 41), MapPresence::Present);
}

TEST(SkirmishLevels, AnExternalFileIsOpened)
{
	EXPECT_EQ(ComputeMapPresence(true, -1, -1, -1), MapPresence::Open);
}
