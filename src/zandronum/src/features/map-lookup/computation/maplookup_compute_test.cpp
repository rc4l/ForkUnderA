// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/map-lookup/computation/maplookup_compute.h"

#include <gtest/gtest.h>

using namespace zx::maplookup;

TEST(MapLookup, AMapWithNoLumpIsAbsent)
{
	// [Doruk-Aksoy] The BFG edition's MAPINFO naming No Rest for the Living's maps without them.
	EXPECT_EQ(ComputeMapPresence(false, -1, -1, -1), MapPresence::Absent);
}

TEST(MapLookup, AMapInAWadIsOpened)
{
	EXPECT_EQ(ComputeMapPresence(false, 12, -1, -1), MapPresence::Open);
	// [Doruk-Aksoy] Loaded after a pk3's file of the same name, so P_OpenMapData reads it.
	EXPECT_EQ(ComputeMapPresence(false, 900, 40, 30), MapPresence::Open);
}

TEST(MapLookup, APk3sMapFileIsThereByItsLump)
{
	EXPECT_EQ(ComputeMapPresence(false, -1, 40, -1), MapPresence::Present);
	EXPECT_EQ(ComputeMapPresence(false, -1, -1, 41), MapPresence::Present);
	// [Doruk-Aksoy] A WAD's lump of that name loaded before the pk3 loses to its file, as in P_OpenMapData.
	EXPECT_EQ(ComputeMapPresence(false, 12, 40, -1), MapPresence::Present);
	EXPECT_EQ(ComputeMapPresence(false, 12, -1, 41), MapPresence::Present);
}

TEST(MapLookup, AnExternalFileIsOpened)
{
	EXPECT_EQ(ComputeMapPresence(true, -1, -1, -1), MapPresence::Open);
}

TEST(MapLookup, APk3sMapFileIsTheLaterOfItsTwoLumps)
{
	EXPECT_EQ(ComputeMapFileLump(40, -1), 40);
	EXPECT_EQ(ComputeMapFileLump(-1, 41), 41);
	// [Doruk-Aksoy] A .map loaded after the .wad of the same name wins, and loses when loaded before it.
	EXPECT_EQ(ComputeMapFileLump(40, 41), 41);
	EXPECT_EQ(ComputeMapFileLump(41, 40), 41);
	EXPECT_EQ(ComputeMapFileLump(-1, -1), -1);
}
