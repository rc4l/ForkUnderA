// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sprite-offsets/computation/sprofs_compute.h"

#include <gtest/gtest.h>

using namespace zx::spriteoffsets;

namespace {

const SprofsScope kOwnFile = { false, false };
const SprofsScope kIwad = { true, false };
const SprofsScope kIwadForced = { true, true };

// [Doruk-Aksoy] The engine pk3 is file 0, the IWAD file 1 and a PWAD file 2, as FUA loads them.
const int kEngine = 0, kIwadFile = 1, kPwad = 2;

} // namespace

TEST(Sprofs, ScopeReadsBothKeywordsWithCaseIgnored)
{
	EXPECT_TRUE(ComputeSprofsScope("iwad").iwadOnly);
	EXPECT_FALSE(ComputeSprofsScope("IWAD").forced);
	const SprofsScope forced = ComputeSprofsScope("IwadForced");
	EXPECT_TRUE(forced.iwadOnly);
	EXPECT_TRUE(forced.forced);
}

TEST(Sprofs, ScopeDefaultsForNoneOrAnUnknownWord)
{
	for (const char *option : { (const char *)nullptr, "", "pwad", "iwadx", "iwa" })
	{
		const SprofsScope scope = ComputeSprofsScope(option);
		EXPECT_FALSE(scope.iwadOnly);
		EXPECT_FALSE(scope.forced);
	}
}

TEST(Sprofs, SpriteKeyIsTheFirstFourCharacters)
{
	EXPECT_EQ(ComputeSpriteKey("TROOA1"), ComputeSpriteKey("TROOB2C8"));
	EXPECT_NE(ComputeSpriteKey("TROOA1"), ComputeSpriteKey("TRO2A1"));
	EXPECT_EQ(ComputeSpriteKey("AB"), 0x4241u);
	EXPECT_EQ(ComputeSpriteKey(""), 0u);
	EXPECT_EQ(ComputeSpriteKey("\xff" "ABC"), 0x434241ffu);
}

TEST(Sprofs, DefaultScopeMovesOnlyItsOwnFilesSprites)
{
	EXPECT_TRUE(ComputeSprofsApplies(kOwnFile, kPwad, kPwad, kIwadFile, kIwadFile, false));
	EXPECT_FALSE(ComputeSprofsApplies(kOwnFile, kIwadFile, kPwad, kIwadFile, kIwadFile, false));
	// [Doruk-Aksoy] The IWAD's own SPROFS moves its sprites even when a PWAD replaces some frames.
	EXPECT_TRUE(ComputeSprofsApplies(kOwnFile, kIwadFile, kIwadFile, kIwadFile, kIwadFile, true));
}

TEST(Sprofs, IwadScopeMovesOnlyIwadSprites)
{
	EXPECT_TRUE(ComputeSprofsApplies(kIwad, kIwadFile, kEngine, kIwadFile, kIwadFile, false));
	EXPECT_FALSE(ComputeSprofsApplies(kIwad, kPwad, kPwad, kIwadFile, kIwadFile, false));
	EXPECT_FALSE(ComputeSprofsApplies(kIwad, kEngine, kEngine, kIwadFile, kIwadFile, false));
	EXPECT_TRUE(ComputeSprofsApplies(kIwad, 3, kEngine, 1, 3, false));
}

TEST(Sprofs, PartlyReplacedSpritesKeepTheirOffsetsUnlessForced)
{
	EXPECT_FALSE(ComputeSprofsApplies(kIwad, kIwadFile, kEngine, kIwadFile, kIwadFile, true));
	EXPECT_TRUE(ComputeSprofsApplies(kIwadForced, kIwadFile, kEngine, kIwadFile, kIwadFile, true));
	EXPECT_FALSE(ComputeSprofsApplies(kIwadForced, kPwad, kEngine, kIwadFile, kIwadFile, true));
}

TEST(Sprofs, SpriteOffsetFollowsTheHardwareBit)
{
	EXPECT_EQ(ComputeSpriteOffset(10, 25, true, 2), 25);
	EXPECT_EQ(ComputeSpriteOffset(10, 25, true, 3), 25);
	EXPECT_EQ(ComputeSpriteOffset(10, 25, true, 1), 10);
	EXPECT_EQ(ComputeSpriteOffset(10, 25, true, 0), 10);
	EXPECT_EQ(ComputeSpriteOffset(10, 25, false, 2), 10);
}
