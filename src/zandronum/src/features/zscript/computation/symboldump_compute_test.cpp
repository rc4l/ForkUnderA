// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/symboldump_compute.h"

using zs::ComputeSymbolHash;
using zs::ComputeTsvLine;
using zs::ComputeVersionText;

TEST(SymbolDump, AHashIsTenHexDigitsBlindToCaseAndWhitespaceRuns)
{
	const std::string hash = ComputeSymbolHash("(func-declarator Foo\n   (int))");
	EXPECT_EQ(hash.size(), 10u);
	EXPECT_EQ(hash.find_first_not_of("0123456789abcdef"), std::string::npos);
	EXPECT_EQ(ComputeSymbolHash("(FUNC-declarator foo (int))"), hash);
	EXPECT_EQ(ComputeSymbolHash("(func-declarator Foo\t\r\n(int))"), hash);
	EXPECT_EQ(ComputeSymbolHash("\n  (func-declarator Foo (int))\n"), hash);
}

TEST(SymbolDump, AHashMovesWhenTheTextOrItsSpacingBetweenWordsDoes)
{
	EXPECT_NE(ComputeSymbolHash("(a b)"), ComputeSymbolHash("(ab)"));
	EXPECT_NE(ComputeSymbolHash("return 1, 2"), ComputeSymbolHash("return 2, 1"));
	EXPECT_EQ(ComputeSymbolHash(""), "cbf29ce484");
}

TEST(SymbolDump, AVersionDropsAZeroRevisionAndIsEmptyWhenUnset)
{
	EXPECT_EQ(ComputeVersionText(4, 15, 1), "4.15.1");
	EXPECT_EQ(ComputeVersionText(2, 4, 0), "2.4");
	EXPECT_EQ(ComputeVersionText(1, 0, 0), "1.0");
	EXPECT_EQ(ComputeVersionText(0, 0, 0), "");
	EXPECT_EQ(ComputeVersionText(0, 0, 3), "0.0.3");
}

TEST(SymbolDump, ALineJoinsItsCellsByTabsAndKeepsEachOnOneLine)
{
	EXPECT_EQ(ComputeTsvLine({ "fn", "Actor", "Tick" }), "fn\tActor\tTick\n");
	EXPECT_EQ(ComputeTsvLine({ "a\tb", "c\r\nd", "" }), "a b\tc  d\t\n");
	EXPECT_EQ(ComputeTsvLine({}), "\n");
}
