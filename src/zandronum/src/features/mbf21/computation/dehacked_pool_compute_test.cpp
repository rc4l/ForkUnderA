// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "features/mbf21/computation/dehacked_pool_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx::mbf21;

namespace {

// [rc4l] A name table read by index, standing in for OrgSprNames and the engine's sprites.
DehNameAt NamesOf(const std::vector<const char *> &names)
{
	return [&names](unsigned i) { return names[i]; };
}

} // namespace

TEST(DehActorClassNumber, IsTheZeroBasedMobjIndex)
{
	// [rc4l] Eviternity II's "Thing 151 (_Former Corporal)" is what its `FormerCorporal replaces Deh_Actor_150` replaces.
	EXPECT_EQ(150, ComputeDehActorClassNumber(151));
	EXPECT_EQ(145, ComputeDehActorClassNumber(146));
}

TEST(DehActorClassNumber, FirstLazyThingFollowsTheStaticPool)
{
	// [rc4l] The static pool ends at Thing 500 (Deh_Actor_499), so Thing 501's lazily made class must not reuse that name.
	EXPECT_EQ(499, ComputeDehActorClassNumber(500));
	EXPECT_EQ(500, ComputeDehActorClassNumber(501));
}

TEST(DehSpriteLookup, FindsTheSpriteThePatchNames)
{
	std::vector<const char *> patch = { "TROO", "SP00", "GDPU" };
	std::vector<const char *> sprites = { "TNT1", "TROO", "GDPU" };
	int sprite = -1;
	EXPECT_EQ(DEHSPRITE_Found, ComputeDehSpriteLookup(2, 3, NamesOf(patch), 3, NamesOf(sprites), &sprite));
	EXPECT_EQ(2, sprite);
}

TEST(DehSpriteLookup, ComparesOnlyFourCharacters)
{
	std::vector<const char *> patch = { "GDPUX" };
	std::vector<const char *> sprites = { "GDPUY" };
	int sprite = -1;
	EXPECT_EQ(DEHSPRITE_Found, ComputeDehSpriteLookup(0, 1, NamesOf(patch), 1, NamesOf(sprites), &sprite));
	EXPECT_EQ(0, sprite);
}

TEST(DehSpriteLookup, NameWithoutSpriteIsUndefined)
{
	std::vector<const char *> patch = { "TROO", "ZOSF" };
	std::vector<const char *> sprites = { "TNT1", "TROO" };
	int sprite = 7;
	EXPECT_EQ(DEHSPRITE_Undefined, ComputeDehSpriteLookup(1, 2, NamesOf(patch), 2, NamesOf(sprites), &sprite));
	EXPECT_EQ(7, sprite);
}

TEST(DehSpriteLookup, NumberPastThePatchNamesIsOutOfRange)
{
	std::vector<const char *> patch = { "TROO" };
	std::vector<const char *> sprites = { "TROO" };
	int sprite = 7;
	EXPECT_EQ(DEHSPRITE_OutOfRange, ComputeDehSpriteLookup(1, 1, NamesOf(patch), 1, NamesOf(sprites), &sprite));
	EXPECT_EQ(7, sprite);
}

TEST(DehSpriteLookup, NegativeNumberIsOutOfRangeNotReadBeforeTheTable)
{
	std::vector<const char *> patch = { "TROO" };
	std::vector<const char *> sprites = { "TROO" };
	int sprite = 7;
	EXPECT_EQ(DEHSPRITE_OutOfRange, ComputeDehSpriteLookup(-1, 1, NamesOf(patch), 1, NamesOf(sprites), &sprite));
	EXPECT_EQ(7, sprite);
}
