// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The symbol dump the functionality tracker reads: one row per declaration the parser sees, nothing from bodies, and hashes that follow the code.

#include <gtest/gtest.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "features/zscript/headless/harness.h"
#include "features/zscript/headless/symboldump.h"
#include "headless.h"

namespace
{
	const char *const Library =
		"class Base : Object native play version(\"4.10\") replaces OldBase\n"
		"{\n"
		"	native int Health, Armor;\n"
		"	native readonly Array<Class<Actor> > Items;\n"
		"	meta int Ammo[4];\n"
		"	deprecated(\"2.4\", \"use Health\") native int OldHealth;\n"
		"	const MAXHEALTH = 100;\n"
		"	static const int Table[] = { 1, 2, 3 };\n"
		"	enum EMode { MODE_A, MODE_B = 1 << 2, MODE_C = (3) };\n"
		"	enum EEmpty { }\n"
		"	struct Inner { int x; }\n"
		"	property prefix: none;\n"
		"	property Health: Health, Armor;\n"
		"	flagdef Shadow: Flags, 3;\n"
		"	flagdef internal Hidden: Flags, 4;\n"
		"	Default { Health 100; +SOLID }\n"
		"	States(Actor) { Spawn: TNT1 A 0 { A_Foo(\"}\"); } Loop; }\n"
		"	native void A_Native(int a = 1, string s = \"{\");\n"
		"	ui virtual int, int Pair(int x) const { if (x) { return 1, 2; } return 0, 0; }\n"
		"	action(Actor) void A_Act() { }\n"
		"	clearscope int Free() { return 1; }\n"
		"	unsafe(clearscope) void Risky() unsafe(const) { }\n"
		"}\n"
		"struct Plain version(\"2.4.0\") unsafe(internal) { native int y; }\n"
		"extend class Base { int extra; void More() {} }\n"
		"mixin class Mix { int mixed; }\n"
		"enum EGlobal : uint8 { G_A, G_B };\n"
		"const GLOBAL_C = 7;\n";

	std::string Lower(std::string text)
	{
		for (char &c : text) c = char(tolower((unsigned char)c));
		return text;
	}

	// [rc4l] Script names are case-insensitive and the dump spells them as the name table first saw them, which the tracker corrects from the text.
	struct NoCase
	{
		bool operator()(const std::string &a, const std::string &b) const { return Lower(a) < Lower(b); }
	};

	typedef std::map<std::string, std::vector<std::string>, NoCase> Rows;

	std::vector<std::string> Cells(const std::string &line)
	{
		std::vector<std::string> cells;
		std::stringstream in(line);
		std::string cell;
		while (std::getline(in, cell, '\t')) cells.push_back(cell);
		if (!line.empty() && line.back() == '\t') cells.push_back("");
		return cells;
	}

	// [rc4l] The dump of a script as rows keyed kind:owner.name, which is how the tracker names them.
	::testing::AssertionResult DumpRows(const std::string &script, Rows &rows)
	{
		if (!zs_harness::Start()) return ::testing::AssertionFailure() << "the library does not compile";
		std::string dump;
		const bool parsed = zs_harness::DumpSymbols({ { "zscript.txt", "version \"4.15.1\"\n#include \"zscript/base.zs\"\n" }, { "zscript/base.zs", script } }, "zscript.txt", dump);
		const std::string output = zs_headless::TakeOutput();
		if (!parsed) return ::testing::AssertionFailure() << output;
		std::stringstream in(dump);
		std::string line;
		while (std::getline(in, line))
		{
			const std::vector<std::string> cells = Cells(line);
			if (cells.size() != 13) return ::testing::AssertionFailure() << "a line with " << cells.size() << " cells: " << line;
			rows[cells[0] + ":" + (cells[1].empty() ? "" : cells[1] + ".") + cells[2]] = cells;
		}
		return ::testing::AssertionSuccess();
	}

	enum Column { Kind, Owner, Name, File, Line, Flags, Scope, Version, Deprecated, Parent, Replaces, Parts, Hash };
}

TEST(SymbolDump, EveryDeclarationAndNothingFromBodies)
{
	Rows rows;
	ASSERT_TRUE(DumpRows(Library, rows));
	std::vector<std::string> ids, want = { "class:Base", "const:Base.MAXHEALTH", "const:Base.Table", "const:GLOBAL_C", "enum:Base.EEmpty",
		"enum:Base.EMode", "enum:EGlobal", "field:Base.Ammo", "field:Base.Armor", "field:Base.Health", "field:Base.Inner.x", "field:Base.Items",
		"field:Base.OldHealth", "field:Base.extra", "field:Mix.mixed", "field:Plain.y", "flag:Base.Hidden", "flag:Base.Shadow", "fn:Base.A_Act",
		"fn:Base.A_Native", "fn:Base.Free", "fn:Base.More", "fn:Base.Pair", "fn:Base.Risky", "mixin:Mix", "prop:Base.Health", "struct:Base.Inner",
		"struct:Plain" };
	for (const auto &row : rows) ids.push_back(Lower(row.first));
	for (auto &id : want) id = Lower(id);
	std::sort(want.begin(), want.end());
	EXPECT_EQ(ids, want);
	EXPECT_EQ(rows["class:Base"][File], "zscript/base.zs");
	EXPECT_EQ(rows["class:Base"][Line], "1");
	EXPECT_EQ(rows["fn:Base.Pair"][Line], "19");
	EXPECT_EQ(std::string(zs_symbols::Columns).size() - std::string(zs_symbols::Columns).find("hash"), 4u);
}

TEST(SymbolDump, ClassHeadsAndQualifiers)
{
	Rows rows;
	ASSERT_TRUE(DumpRows(Library, rows));
	const auto &base = rows["class:Base"];
	EXPECT_EQ(Lower(base[Parent]), "object");
	EXPECT_EQ(Lower(base[Replaces]), "oldbase");
	EXPECT_EQ(base[Scope], "play");
	EXPECT_EQ(base[Version], "4.10");
	EXPECT_EQ(base[Flags], "native");
	EXPECT_EQ(rows["struct:Plain"][Version], "2.4");
	EXPECT_EQ(rows["struct:Plain"][Flags], "unsafe");
	EXPECT_EQ(rows["field:Base.OldHealth"][Deprecated], "2.4");
	EXPECT_EQ(rows["field:Base.OldHealth"][Version], "");
	EXPECT_EQ(rows["field:Base.Items"][Flags], "native readonly");
	EXPECT_EQ(rows["field:Base.Ammo"][Flags], "meta");
	EXPECT_EQ(rows["fn:Base.Pair"][Flags], "virtual const");
	EXPECT_EQ(rows["fn:Base.Pair"][Scope], "ui");
	EXPECT_EQ(rows["fn:Base.A_Act"][Flags], "action");
	EXPECT_EQ(rows["fn:Base.Free"][Scope], "clearscope");
	EXPECT_EQ(rows["fn:Base.Risky"][Flags], "const unsafe");
	EXPECT_EQ(rows["fn:Base.Risky"][Scope], "");
	EXPECT_EQ(rows["flag:Base.Hidden"][Flags], "internal");
	EXPECT_EQ(rows["flag:Base.Shadow"][Flags], "");
	EXPECT_EQ(Lower(rows["flag:Base.Shadow"][Parts]), "flags");
	EXPECT_EQ(Lower(rows["prop:Base.Health"][Parts]), "health,armor");
	EXPECT_EQ(Lower(rows["enum:Base.EMode"][Parts]), "mode_a,mode_b,mode_c");
	EXPECT_EQ(rows["enum:Base.EEmpty"][Parts], "");
	EXPECT_EQ(Lower(rows["enum:EGlobal"][Parts]), "g_a,g_b");
	EXPECT_EQ(rows["mixin:Mix"][Owner], "");
}

TEST(SymbolDump, HashesFollowTheCodeAndNotItsLayout)
{
	Rows rows, edited, spaced;
	ASSERT_TRUE(DumpRows(Library, rows));
	std::string script = Library;
	script.replace(script.find("return 1, 2;"), 12, "return 2, 1;");
	ASSERT_TRUE(DumpRows(script, edited));
	EXPECT_NE(edited["fn:Base.Pair"][Hash], rows["fn:Base.Pair"][Hash]);
	EXPECT_EQ(edited["fn:Base.Free"][Hash], rows["fn:Base.Free"][Hash]);
	EXPECT_NE(rows["field:Base.Health"][Hash], rows["field:Base.Armor"][Hash]);
	script = Library;
	script.replace(script.find("clearscope int Free()"), 21, "// a comment\n\tclearscope   int\n\tFree ( )");
	ASSERT_TRUE(DumpRows(script, spaced));
	for (const auto &row : rows)
	{
		EXPECT_EQ(spaced[row.first][Hash], row.second[Hash]) << row.first;
		EXPECT_EQ(row.second[Hash].size(), 10u) << row.first;
	}
	EXPECT_EQ(spaced["fn:Base.Free"][Line], "22");
	script = Library;
	script.replace(script.find("version(\"4.10\")"), 15, "version(\"4.11\")");
	ASSERT_TRUE(DumpRows(script, edited));
	EXPECT_NE(edited["class:Base"][Hash], rows["class:Base"][Hash]);
}

// [rc4l] A default longer than the printer's old buffer, which overran it under AddressSanitizer when the tracker dumped UZDoom's library.
TEST(SymbolDump, AFloatDefaultOfAnyLengthIsPrintedWithinItsText)
{
	Rows one, two;
	ASSERT_TRUE(DumpRows("class Far { void Reach(double d = 1e300) {} }", one));
	ASSERT_TRUE(DumpRows("class Far { void Reach(double d = 2e300) {} }", two));
	ASSERT_EQ(one.count("fn:Far.Reach"), 1u);
	ASSERT_EQ(two.count("fn:Far.Reach"), 1u);
	EXPECT_NE(one["fn:Far.Reach"][Hash], two["fn:Far.Reach"][Hash]);
}

TEST(SymbolDump, AScriptThatDoesNotParseGivesNoDump)
{
	Rows rows;
	EXPECT_FALSE(DumpRows("class Broken {", rows));
	std::string dump;
	EXPECT_FALSE(zs_harness::DumpSymbols({ { "other.txt", "" } }, "zscript.txt", dump));
	EXPECT_TRUE(dump.empty());
}

// [rc4l] The tracker's run: with ZS_SYMBOLS_ROOT naming a tree whose root is zscript.txt, writes its dump to ZS_SYMBOLS_OUT.
TEST(SymbolDump, WritesTheTreeItIsPointedAt)
{
	const char *root = getenv("ZS_SYMBOLS_ROOT"), *out = getenv("ZS_SYMBOLS_OUT");
	if (root == nullptr || out == nullptr) GTEST_SKIP() << "ZS_SYMBOLS_ROOT and ZS_SYMBOLS_OUT name the tree to dump and where to write it";
	ASSERT_TRUE(zs_harness::Start());
	std::string dump;
	ASSERT_TRUE(zs_harness::DumpSymbols(zs_harness::ReadDirectory(root), "zscript.txt", dump)) << zs_headless::TakeOutput();
	std::ofstream(out, std::ios::binary) << dump;
}
