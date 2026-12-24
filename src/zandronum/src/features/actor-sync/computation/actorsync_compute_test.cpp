// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "features/actor-sync/computation/actorsync_compute.h"

using namespace zx::actorsync;

namespace {

SyncLump Parse(const char *text)
{
	return ComputeParseSyncLump(text, std::strlen(text));
}

typedef std::vector<std::string> Words;

} // namespace

TEST(ActorSync, AKeysPlaceIsItsTurnInTheDeclarations)
{
	const SyncKeys keys = { 2, { 40, 41 } };
	EXPECT_EQ(ComputeSyncPlace(&keys, 40), 0);
	EXPECT_EQ(ComputeSyncPlace(&keys, 41), 1);
	EXPECT_EQ(ComputeSyncPlace(&keys, 42), -1);
	EXPECT_EQ(ComputeSyncPlace(&keys, 0), -1);
	EXPECT_EQ(ComputeSyncPlace(nullptr, 40), -1);
}

TEST(ActorSync, OtherKeysGetTheRoomTheSyncedOnesLeave)
{
	const SyncKeys keys = { 3, { 1, 2, 3 } };
	EXPECT_EQ(ComputeLocalKeyRoom(&keys, 64), 61u);
	EXPECT_EQ(ComputeLocalKeyRoom(nullptr, 64), 64u);
	EXPECT_EQ(ComputeLocalKeyRoom(&keys, 3), 0u);
}

TEST(ActorSync, ALumpNamesClassesAndTheirKeys)
{
	const SyncLump lump = Parse("// a comment\nClass Imp { mood \"heat\" }\n/* two\nlines */ class \"Baron\"\n{\n\trage // why\n}\n");
	EXPECT_TRUE(lump.errors.empty());
	ASSERT_EQ(lump.blocks.size(), 2u);
	EXPECT_EQ(lump.blocks[0].className, "Imp");
	EXPECT_EQ(lump.blocks[0].keys, (Words{ "mood", "heat" }));
	EXPECT_EQ(lump.blocks[0].line, 2);
	EXPECT_EQ(lump.blocks[1].className, "Baron");
	EXPECT_EQ(lump.blocks[1].keys, (Words{ "rage" }));
	EXPECT_EQ(lump.blocks[1].line, 4);
	EXPECT_TRUE(Parse("").blocks.empty());
	EXPECT_TRUE(Parse("/* never closed").errors.empty());
	EXPECT_TRUE(Parse("/").blocks.empty());
}

// [Doruk-Aksoy] Each block it cannot read is one error with its line, and the next block is still read.
TEST(ActorSync, ABlockItCannotReadIsSkippedWithItsLine)
{
	const struct { const char *text; const char *error; } cases[] = {
		{ "Actor Imp { a }\nClass Ok { k }", "line 1: expected 'Class', not 'Actor'" },
		{ "Classy Imp { a }\nClass Ok { k }", "line 1: expected 'Class', not 'Classy'" },
		{ "Clas Imp { a }\nClass Ok { k }", "line 1: expected 'Class', not 'Clas'" },
		{ "Class { a }\nClass Ok { k }", "line 1: expected a class name, not '{'" },
		{ "Class Imp a }\nClass Ok { k }", "line 1: expected '{' after Imp, not 'a'" },
		{ "Class Imp { a, b }\nClass Ok { k }", "line 1: expected a key or '}' in Imp's block, not ','" },
		{ "Class Imp { a None }\nClass Ok { k }", "line 1: expected a key or '}' in Imp's block, not 'None'" },
		{ "Class Imp { \"a\n}\nClass Ok { k }", "line 1: expected a key or '}' in Imp's block, not 'a'" },
		{ "Class Imp { \"\" }\nClass Ok { k }", "line 1: expected a key or '}' in Imp's block, not ''" },
		{ "\nClass Imp { }\nClass Ok { k }", "line 2: Imp names no key" },
	};
	for (const auto &c : cases)
	{
		const SyncLump lump = Parse(c.text);
		EXPECT_EQ(lump.errors, (Words{ c.error })) << c.text;
		ASSERT_EQ(lump.blocks.size(), 1u) << c.text;
		EXPECT_EQ(lump.blocks[0].className, "Ok");
	}
	const SyncLump open = Parse("Class Imp { a \"b");
	EXPECT_TRUE(open.blocks.empty());
	EXPECT_EQ(open.errors, (Words{ "line 1: expected a key or '}' in Imp's block, not 'b'" }));
	EXPECT_EQ(Parse("Class Imp { a").errors, (Words{ "line 1: expected a key or '}' in Imp's block, not the end of the lump" }));
}

TEST(ActorSync, AClassAddsItsKeysAfterItsParentsUpToTheCap)
{
	SyncKeys keys = { 2, { 10, 11 } };
	EXPECT_TRUE(ComputeAddSyncKeys(keys, { 11, 12, 12 }).empty());
	EXPECT_EQ(keys.count, 3);
	EXPECT_EQ(keys.names[2], 12);
	EXPECT_EQ(ComputeAddSyncKeys(keys, { 13, 14, 15, 16, 17, 18, 19, 10 }), (std::vector<int>{ 18, 19 }));
	EXPECT_EQ(keys.count, kMaxSyncKeys);
	EXPECT_EQ(keys.names[kMaxSyncKeys - 1], 17);
}

TEST(ActorSync, AClassSyncsWhereItsClientsHaveACopy)
{
	EXPECT_EQ(ComputeSyncClassKind(false, false, false, false), kSyncs);
	EXPECT_EQ(ComputeSyncClassKind(true, true, true, true), kSyncsNoPlayer);
	EXPECT_EQ(ComputeSyncClassKind(false, true, true, false), kSyncsNoCopy);
	EXPECT_EQ(ComputeSyncClassKind(false, false, true, false), kSyncsOnceNetworked);
	EXPECT_EQ(ComputeSyncClassKind(false, false, false, true), kSyncsOnceNetworked);
}

TEST(ActorSync, AGenerationIsNewWithEachChangeAndZeroWithNoneSet)
{
	uint16_t counter = 0;
	EXPECT_EQ(ComputeSyncGeneration(counter, false, true), 1);
	EXPECT_EQ(ComputeSyncGeneration(counter, false, true), 1);
	EXPECT_EQ(ComputeSyncGeneration(counter, true, true), 2);
	EXPECT_EQ(ComputeSyncGeneration(counter, true, false), 0);
	EXPECT_EQ(ComputeSyncGeneration(counter, true, true), 4);
	counter = 0xFFFF;
	EXPECT_EQ(ComputeSyncGeneration(counter, true, true), 1);
}
