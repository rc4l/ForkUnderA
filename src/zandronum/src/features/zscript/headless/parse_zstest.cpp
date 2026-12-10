// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/headless/harness.h"
#include "headless.h"

// [rc4l] Found by the parser fuzz: a quote left open at the end of a file ran the scanner's string rule past the buffer.
TEST(Scanner, UnterminatedStringAtTheEndIsRejected)
{
	ASSERT_TRUE(zs_harness::Start());
	EXPECT_FALSE(zs_harness::Parse("version \"4.15.1\"\nclass ScanOpen { string s; }\nconst X = \"abc"));
	EXPECT_FALSE(zs_harness::Parse("\""));
	zs_headless::TakeOutput();
}

// [rc4l] Found by the parser fuzz: after a syntax error in a state's function the scanner was back in state mode, which had no rule for a quote left open, so it never moved on.
TEST(Scanner, AQuoteLeftOpenInStatesIsRejected)
{
	ASSERT_TRUE(zs_harness::Start());
	EXPECT_FALSE(zs_harness::Parse("class ScanStates : Actor { States { TNT1 A 1 { A_Log(1 J\"x); }"));
	EXPECT_FALSE(zs_harness::Parse("class ScanStateQuote : Actor { States { Spawn: TNT1 A 1 \""));
	zs_headless::TakeOutput();
}

TEST(Scanner, StringsStillEscapeQuotes)
{
	ASSERT_TRUE(zs_harness::Start());
	zs_headless::TakeOutput();
	const bool parsed = zs_harness::Parse("version \"4.15.1\"\nconst ScanQuote = \"b \\\" c\";\n");
	EXPECT_TRUE(parsed) << zs_headless::TakeOutput();
}

// [rc4l] A rejected parse left the error counter raised, so the harness rejected every parse after it.
TEST(Scanner, AParseAfterARejectedOneStartsClean)
{
	ASSERT_TRUE(zs_harness::Start());
	EXPECT_FALSE(zs_harness::Parse("class { }"));
	zs_headless::TakeOutput();
	const bool parsed = zs_harness::Parse("version \"4.15.1\"\nconst ScanClean = \"a\nb \\\" c\";\n");
	EXPECT_TRUE(parsed) << zs_headless::TakeOutput();
}

TEST(Scanner, StringsStillSpanLines)
{
	ASSERT_TRUE(zs_harness::Start());
	zs_headless::TakeOutput();
	const bool parsed = zs_harness::Parse("version \"4.15.1\"\nconst ScanLines = \"a\nb\";\n");
	EXPECT_TRUE(parsed) << zs_headless::TakeOutput();
}

// [rc4l] Found by the parser fuzz: a unary minus or plus on empty parentheses read the operand error recovery left null.
TEST(Parser, UnarySignOnEmptyParenthesesIsRejected)
{
	ASSERT_TRUE(zs_harness::Start());
	EXPECT_FALSE(zs_harness::Parse("class ParseNeg { void F() { int a = -(); } }"));
	EXPECT_FALSE(zs_harness::Parse("class ParsePos { void F() { int a = +(); } }"));
	EXPECT_FALSE(zs_harness::Parse("class ParseChain { void F() { Destroy*---------(); } }"));
	zs_headless::TakeOutput();
	EXPECT_TRUE(zs_harness::Parse("version \"4.15.1\"\nclass ParseSigns { void F() { int a = -(1); int b = +(2); int c = -a; } }\n")) << zs_headless::TakeOutput();
}
