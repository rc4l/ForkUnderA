// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "savemapwad_compute.h"

#include <gtest/gtest.h>

// [Doruk-Aksoy] A save of the IWAD's map names no wad, and loads only while no pwad replaces that map.
TEST(ComputeSaveMapWadMatches, IwadMapLoadsOnlyWhileNoPwadReplacesIt)
{
	EXPECT_TRUE(ComputeSaveMapWadMatches(nullptr, nullptr));
	EXPECT_FALSE(ComputeSaveMapWadMatches(nullptr, "over.wad"));
}

// [Doruk-Aksoy] A save of a pwad's map loads only while that pwad still supplies it, not the IWAD and not a later pwad.
TEST(ComputeSaveMapWadMatches, PwadMapLoadsOnlyFromThatPwad)
{
	EXPECT_TRUE(ComputeSaveMapWadMatches("a.wad", "a.wad"));
	EXPECT_FALSE(ComputeSaveMapWadMatches("a.wad", nullptr));
	EXPECT_FALSE(ComputeSaveMapWadMatches("a.wad", "b.wad"));
}

// [Doruk-Aksoy] Names compare without case, as the engine finds loaded wads, and a name that only starts the other differs.
TEST(ComputeSaveMapWadMatches, NamesCompareWithoutCaseAndInFull)
{
	EXPECT_TRUE(ComputeSaveMapWadMatches("Sunder.WAD", "sunder.wad"));
	EXPECT_FALSE(ComputeSaveMapWadMatches("a.wad", "a.wad2"));
	EXPECT_FALSE(ComputeSaveMapWadMatches("a.wad2", "a.wad"));
}
