// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/colornames/computation/colornames_compute.h"

#include <gtest/gtest.h>

using zx::ColorNames;
using zx::ComputeColorByName;
using zx::ComputeColorNames;

namespace {

const char *const kTable =
	"! $XConsortium: rgb.txt 10.41 94/02/20 $\r\n"
	"255 250 250\t\tsnow\r\n"
	"248 248 255\t\tghost white\r\n"
	"  0   0 128\t\tNavyBlue  \t\r\n"
	"\r\n"
	"! a comment further down\n"
	"1 2 3 snow\n"
	"190 190 190 gray";

TEST(ColorNames, EveryLineIsFoundByItsNameInAnyCase)
{
	ColorNames names;
	EXPECT_TRUE(ComputeColorNames(kTable, names));
	EXPECT_EQ(names.size(), 4u);
	EXPECT_EQ(ComputeColorByName(names, "ghost white"), "#f8f8ff");
	EXPECT_EQ(ComputeColorByName(names, "Ghost White"), "#f8f8ff");
	EXPECT_EQ(ComputeColorByName(names, "navyblue"), "#000080");
	EXPECT_EQ(ComputeColorByName(names, "GRAY"), "#bebebe");
}

TEST(ColorNames, TheFirstOfTwoLinesWithOneNameIsKept)
{
	ColorNames names;
	ComputeColorNames(kTable, names);
	EXPECT_EQ(ComputeColorByName(names, "snow"), "#fffafa");
}

TEST(ColorNames, WhatIsNoNameHasNoColour)
{
	ColorNames names;
	ComputeColorNames(kTable, names);
	for (const char *name : { "", "ghost", "white", "ghost  white", "snow ", "#ff0000", "ff 00 00" })
		EXPECT_EQ(ComputeColorByName(names, name), "") << name;
}

TEST(ColorNames, ABrokenTableKeepsTheNamesBeforeTheBreak)
{
	ColorNames names;
	EXPECT_FALSE(ComputeColorNames("1 2 3 one\n4 five 6 two\n7 8 9 three\n", names));
	EXPECT_EQ(ComputeColorByName(names, "one"), "#010203");
	EXPECT_EQ(ComputeColorByName(names, "three"), "");
	EXPECT_TRUE(ComputeColorNames("", names));
	EXPECT_TRUE(names.empty());
	EXPECT_TRUE(ComputeColorNames("1 2 3 \n", names));
}

TEST(ColorNames, ATableMayEndInAComment)
{
	ColorNames names;
	EXPECT_TRUE(ComputeColorNames("1 2 3 one\n! the end", names));
	EXPECT_EQ(names.size(), 1u);
}

} // namespace
