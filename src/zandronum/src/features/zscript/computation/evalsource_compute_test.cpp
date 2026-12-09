// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/zscript/computation/evalsource_compute.h"

TEST(EvalSourceCompute, ClassNameCarriesTheSerial)
{
	EXPECT_EQ(zs::ComputeEvalClassName(0), "FuaZsEval0");
	EXPECT_EQ(zs::ComputeEvalClassName(42), "FuaZsEval42");
}

TEST(EvalSourceCompute, WrapsTheLineInAStaticRun)
{
	EXPECT_EQ(zs::ComputeEvalSource("int a = 1;", "C"),
		"version \"4.15.1\"\nclass C\n{\n\tstatic void Run()\n\t{\n\t\tint a = 1;\n\t}\n}\n");
}

TEST(EvalSourceCompute, AddsTheMissingSemicolon)
{
	EXPECT_NE(zs::ComputeEvalSource("Console.Printf(\"x\")", "C").find("Console.Printf(\"x\");\n"), std::string::npos);
}

TEST(EvalSourceCompute, TrailingSpaceDoesNotHideTheSemicolon)
{
	EXPECT_NE(zs::ComputeEvalSource("a = 1; \t\r\n", "C").find("a = 1;\n"), std::string::npos);
	EXPECT_EQ(zs::ComputeEvalSource("a = 1; \t", "C").find(";;"), std::string::npos);
}

TEST(EvalSourceCompute, ABlockNeedsNoSemicolon)
{
	EXPECT_NE(zs::ComputeEvalSource("if (true) { }", "C").find("if (true) { }\n"), std::string::npos);
}

TEST(EvalSourceCompute, CommandLineIsTheTextAfterTheName)
{
	EXPECT_EQ(zs::ComputeEvalCommandLine("fua_zs_eval  Console.Printf(\"%d\", 1)", 3, "Console.Printf("), "Console.Printf(\"%d\", 1)");
}

TEST(EvalSourceCompute, CommandLineTakesTheOneQuotedArgumentUnescaped)
{
	EXPECT_EQ(zs::ComputeEvalCommandLine("fua_zs_eval \"int a = 1; a++\"", 2, "int a = 1; a++"), "int a = 1; a++");
}

TEST(EvalSourceCompute, CommandLineQuoteInsideIsKeptRaw)
{
	EXPECT_EQ(zs::ComputeEvalCommandLine("fua_zs_eval \"a\" + \"b\"", 4, "a"), "\"a\" + \"b\"");
}

TEST(EvalSourceCompute, CommandLineWithNothingAfterTheNameIsEmpty)
{
	EXPECT_EQ(zs::ComputeEvalCommandLine("fua_zs_eval", 1, ""), "");
	EXPECT_EQ(zs::ComputeEvalCommandLine("fua_zs_eval \t ", 1, ""), "");
}

TEST(EvalSourceCompute, AnEmptyLineGivesAnEmptyBody)
{
	EXPECT_EQ(zs::ComputeEvalSource("  ", "C"), "version \"4.15.1\"\nclass C\n{\n\tstatic void Run()\n\t{\n\t\t\n\t}\n}\n");
}
