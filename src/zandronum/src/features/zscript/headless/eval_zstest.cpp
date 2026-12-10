// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include <vector>
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/eval.h"
#include "headless.h"

namespace
{
	// [rc4l] Runs a line on the started library and hands back what it printed.
	std::string Eval(const char *line, bool &ok)
	{
		zs_headless::TakeOutput();
		ok = zs::EvalLine(line);
		return zs_headless::TakeOutput();
	}
}

TEST(Eval, PrintsWhatTheLineComputes)
{
	ASSERT_TRUE(zs_harness::Start());
	bool ok;
	const std::string out = Eval("Console.Printf(\"%d %.1f\", 2 + 3 * 4, 1.5 * 3)", ok);
	EXPECT_TRUE(ok) << out;
	EXPECT_NE(out.find("14 4.5"), std::string::npos) << out;
}

TEST(Eval, ParseErrorFailsAndIsPrinted)
{
	ASSERT_TRUE(zs_harness::Start());
	bool ok;
	const std::string out = Eval("int = ;", ok);
	EXPECT_FALSE(ok);
	EXPECT_NE(out.find("errors while parsing"), std::string::npos) << out;
}

TEST(Eval, UnknownNameFailsWhenBuilding)
{
	ASSERT_TRUE(zs_harness::Start());
	bool ok;
	const std::string out = Eval("Console.Printf(\"%d\", nosuchname)", ok);
	EXPECT_FALSE(ok);
	EXPECT_NE(out.find("nosuchname"), std::string::npos) << out;
}

TEST(Eval, CompileErrorLeavesNothingForTheNextLineToBuild)
{
	ASSERT_TRUE(zs_harness::Start());
	bool ok;
	const std::string bad = Eval("} void Bad(NoSuchType t) {", ok);
	EXPECT_FALSE(ok);
	EXPECT_NE(bad.find("NoSuchType"), std::string::npos) << bad;
	const std::string good = Eval("Console.Printf(\"after\")", ok);
	EXPECT_TRUE(ok) << good;
	EXPECT_NE(good.find("after"), std::string::npos) << good;
}

TEST(Eval, AbortFailsWithItsMessage)
{
	ASSERT_TRUE(zs_harness::Start());
	bool ok;
	const std::string out = Eval("ThrowAbortException(\"boom %d\", 7)", ok);
	EXPECT_FALSE(ok);
	EXPECT_NE(out.find("boom 7"), std::string::npos) << out;
	EXPECT_NE(out.find("FuaZsEval"), std::string::npos) << out;
}

TEST(Eval, TheSourceIsPutBackAfterEachLine)
{
	ASSERT_TRUE(zs_harness::Start());
	const zs::LumpSource *before = zs::GetLumpSource();
	bool ok;
	Eval("int = ;", ok);
	Eval("Console.Printf(\"x\")", ok);
	EXPECT_EQ(zs::GetLumpSource(), before);
}

TEST(Eval, LumpSourcePassesOtherLumpsThrough)
{
	ASSERT_TRUE(zs_harness::Start());
	zs::EvalLumpSource lumps;
	lumps.base = zs::GetLumpSource();
	lumps.name = "line.zs";
	lumps.text = "abc";

	EXPECT_EQ(lumps.FindFullName("LINE.ZS"), zs::EvalLump);
	EXPECT_EQ(lumps.Container(zs::EvalLump), zs::EvalLump);
	EXPECT_EQ(lumps.Length(zs::EvalLump), 3);
	char text[3];
	lumps.Read(zs::EvalLump, text);
	EXPECT_EQ(std::string(text, 3), "abc");
	EXPECT_STREQ(lumps.FullName(zs::EvalLump).GetChars(), "line.zs");
	EXPECT_STREQ(lumps.ContainerName(zs::EvalLump).GetChars(), "fua_zs_eval");

	const int lump = lumps.FindFullName("zscript.txt");
	ASSERT_EQ(lump, lumps.base->FindFullName("zscript.txt"));
	ASSERT_GE(lump, 0);
	EXPECT_EQ(lumps.Container(lump), lumps.base->Container(lump));
	EXPECT_EQ(lumps.Length(lump), lumps.base->Length(lump));
	std::vector<char> mine(lumps.Length(lump)), theirs(lumps.Length(lump));
	lumps.Read(lump, mine.data());
	lumps.base->Read(lump, theirs.data());
	EXPECT_EQ(mine, theirs);
	EXPECT_STREQ(lumps.FullName(lump).GetChars(), lumps.base->FullName(lump).GetChars());
	EXPECT_STREQ(lumps.ContainerName(0).GetChars(), "fua_core");
}
