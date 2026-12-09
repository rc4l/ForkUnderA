// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/support-wad/computation/supportwad_compute.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using zx::supportwad::ComputeJoinInPlace;
using zx::supportwad::ComputeLoadSupportWad;
using zx::supportwad::ComputeSupportWadCandidates;

TEST(SupportWadCompute, LoadsOnlyWhenWantedAndOutsideANetgame)
{
	EXPECT_TRUE(ComputeLoadSupportWad(true, false, false));
	EXPECT_FALSE(ComputeLoadSupportWad(false, false, false));
	EXPECT_FALSE(ComputeLoadSupportWad(true, true, false));
	EXPECT_FALSE(ComputeLoadSupportWad(true, false, true));
}

TEST(SupportWadCompute, AJoinRestartsToDropALoadedSupportWad)
{
	EXPECT_TRUE(ComputeJoinInPlace(true, true, false));
	EXPECT_FALSE(ComputeJoinInPlace(true, true, true));
	// [Doruk-Aksoy] Switching maps alone keeps it.
	EXPECT_TRUE(ComputeJoinInPlace(true, false, true));
	EXPECT_FALSE(ComputeJoinInPlace(false, false, false));
}

TEST(SupportWadCompute, LooksBesideTheIwadFirstThenEachFolderOnce)
{
	const std::vector<std::string> got = ComputeSupportWadCandidates("id24res.wad", "C:/Games/Doom/DOOM2.WAD",
		{ "D:/wads", "D:/wads/", "", "E:\\steam\\", "C:/Games/Doom" });
	const std::vector<std::string> want = { "C:/Games/Doom/id24res.wad", "D:/wads/id24res.wad", "E:\\steam\\id24res.wad" };
	EXPECT_EQ(want, got);
}

TEST(SupportWadCompute, AnIwadWithoutAFolderIsLookedForHere)
{
	EXPECT_EQ(std::vector<std::string>({ "id24res.wad" }), ComputeSupportWadCandidates("id24res.wad", "doom2.wad", {}));
	EXPECT_EQ(std::vector<std::string>({ "C:\\d\\id24res.wad" }), ComputeSupportWadCandidates("id24res.wad", "C:\\d\\doom2.wad", {}));
}

TEST(SupportWadCompute, AnIwadWithoutASupportWadHasNothingToLookFor)
{
	EXPECT_TRUE(ComputeSupportWadCandidates("", "C:/doom2.wad", { "D:/wads" }).empty());
}
