// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 rc4l

#include "features/iwad-startup/computation/gamefile_compute.h"

#include <gtest/gtest.h>

using namespace zx;

namespace
{

std::string Long(unsigned value)
{
	std::string out;
	for (int i = 0; i < 4; ++i)
		out += static_cast<char>((value >> (8 * i)) & 255);
	return out;
}

std::string Entry(const char *name)
{
	std::string out(16, '\0');
	for (size_t i = 0; name[i] != '\0'; ++i)
		out[8 + i] = name[i];
	return out;
}

} // namespace

TEST(IwadDirectory, IsReadFromAGamesHeadOnly)
{
	long long offset = 0;
	size_t bytes = 0;
	EXPECT_TRUE(ComputeIwadDirectory("IWAD" + Long(3) + Long(0x89abcdefu), offset, bytes));
	EXPECT_EQ(0x89abcdefLL, offset);
	EXPECT_EQ(48u, bytes);
	EXPECT_FALSE(ComputeIwadDirectory("PWAD" + Long(3) + Long(12), offset, bytes));
	EXPECT_FALSE(ComputeIwadDirectory("IWAD" + Long(3), offset, bytes));
	EXPECT_FALSE(ComputeIwadDirectory("IWAD" + Long(0xffffffffu) + Long(12), offset, bytes));
}

TEST(HasPalette, LooksForTheWholeName)
{
	EXPECT_TRUE(ComputeHasPalette(Entry("MAP01") + Entry("PLAYPAL")));
	EXPECT_FALSE(ComputeHasPalette(Entry("MAP01") + Entry("PLAYPAL2")));
	EXPECT_FALSE(ComputeHasPalette(""));
	EXPECT_FALSE(ComputeHasPalette(Entry("PLAYPAL").substr(0, 15)));
}
