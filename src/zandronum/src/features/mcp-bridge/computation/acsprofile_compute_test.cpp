// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/mcp-bridge/computation/acsprofile_compute.h"

#include <gtest/gtest.h>

using namespace zx::mcp;

static AcsProfileRow Row(const char *module, const char *name, const char *caller, std::initializer_list<uint32_t> runs)
{
	AcsProfileRow row{ module, name, caller, AcsTally() };
	for (uint32_t instr : runs)
		ComputeAcsTallyAdd(row.tally, instr);
	return row;
}

TEST(AcsProfile, ATallyKeepsTheRunsTheirTotalAndTheFewestAndMost)
{
	AcsTally t;
	EXPECT_EQ(t.runs, 0u);
	ComputeAcsTallyAdd(t, 40);
	ComputeAcsTallyAdd(t, 7);
	ComputeAcsTallyAdd(t, 90);
	EXPECT_EQ(t.total, 137u);
	EXPECT_EQ(t.runs, 3u);
	EXPECT_EQ(t.min, 7u);
	EXPECT_EQ(t.max, 90u);
}

// [MGOOOOOO] The engine counts a run once per key, so a module, script and caller each make a key of their own.
TEST(AcsProfile, EachModuleScriptAndCallerIsAKeyOfItsOwn)
{
	int moduleA, moduleB, classA, classB;
	AcsCallerTable table;
	ComputeAcsTallyAdd(table[{ &moduleA, 3, &classA }], 10);
	ComputeAcsTallyAdd(table[{ &moduleA, 3, &classA }], 5);
	ComputeAcsTallyAdd(table[{ &moduleA, 3, &classB }], 1);
	ComputeAcsTallyAdd(table[{ &moduleA, 4, &classA }], 1);
	ComputeAcsTallyAdd(table[{ &moduleB, 3, &classA }], 1);
	ComputeAcsTallyAdd(table[{ &moduleA, 3, nullptr }], 1);
	EXPECT_EQ(table.size(), 5u);
	EXPECT_EQ(table[(AcsCallerKey{ &moduleA, 3, &classA })].total, 15u);
	EXPECT_EQ(AcsCallerKeyHash()({ &moduleA, 3, &classA }), AcsCallerKeyHash()({ &moduleA, 3, &classA }));
}

TEST(AcsProfile, TheTopIsMostInstructionsFirstWithTiesInNameOrder)
{
	const std::vector<AcsProfileRow> top = ComputeAcsProfileTop({
		Row("CBMACS", "\"b\"", "", { 5 }),
		Row("CBMACS", "\"a\"", "", { 5 }),
		Row("CORE", "\"big\"", "", { 100, 1 }),
		Row("ACS", "\"z\"", "", { 5 }),
	}, 0);
	ASSERT_EQ(top.size(), 4u);
	EXPECT_EQ(top[0].name, "\"big\"");
	EXPECT_EQ(top[1].module, "ACS");
	EXPECT_EQ(top[2].name, "\"a\"");
	EXPECT_EQ(top[3].name, "\"b\"");
}

TEST(AcsProfile, RowsWithoutARunAreLeftOutAndALimitCutsTheRest)
{
	const std::vector<AcsProfileRow> top = ComputeAcsProfileTop({
		Row("M", "1", "", {}), Row("M", "2", "", { 3 }), Row("M", "3", "", { 2 }), Row("M", "4", "", { 1 }),
	}, 2);
	ASSERT_EQ(top.size(), 2u);
	EXPECT_EQ(top[0].name, "2");
	EXPECT_EQ(top[1].name, "3");
	EXPECT_EQ(ComputeAcsProfileTop({ Row("M", "1", "", { 1 }) }, 5).size(), 1u);
}

// [MGOOOOOO] Two modules of one name (a library loaded twice) give one row, so the order never hangs on where they were loaded.
TEST(AcsProfile, RowsOfTheSameNamesAreSummed)
{
	const std::vector<AcsProfileRow> top = ComputeAcsProfileTop({
		Row("LIB", "7", "Imp", { 10, 2 }), Row("LIB", "7", "Imp", { 30 }), Row("LIB", "7", "Zombie", { 1 }),
	}, 0);
	ASSERT_EQ(top.size(), 2u);
	EXPECT_EQ(top[0].caller, "Imp");
	EXPECT_EQ(top[0].tally.total, 42u);
	EXPECT_EQ(top[0].tally.runs, 3u);
	EXPECT_EQ(top[0].tally.min, 2u);
	EXPECT_EQ(top[0].tally.max, 30u);
}

TEST(AcsProfile, TheReplyNamesTheSplitAndEachRow)
{
	EXPECT_EQ(ComputeAcsProfileJson(false, {}, {}, {}), "{\"callers_on\":false,\"scripts\":[],\"functions\":[],\"callers\":[]}");
	EXPECT_EQ(ComputeAcsProfileJson(true, { Row("CBM", "\"cbm_\\x\"", "", { 4, 2 }) }, { Row("CBM", "Dist", "", { 9 }) },
		{ Row("CBM", "12", "DoomImp", { 4 }), Row("CBM", "12", "", { 2 }) }),
		"{\"callers_on\":true,"
		"\"scripts\":[{\"module\":\"CBM\",\"name\":\"\\\"cbm_\\\\x\\\"\",\"total\":6,\"runs\":2,\"min\":2,\"max\":4}],"
		"\"functions\":[{\"module\":\"CBM\",\"name\":\"Dist\",\"total\":9,\"runs\":1,\"min\":9,\"max\":9}],"
		"\"callers\":[{\"module\":\"CBM\",\"name\":\"12\",\"caller\":\"DoomImp\",\"total\":4,\"runs\":1,\"min\":4,\"max\":4},"
		"{\"module\":\"CBM\",\"name\":\"12\",\"caller\":\"\",\"total\":2,\"runs\":1,\"min\":2,\"max\":2}]}");
}
