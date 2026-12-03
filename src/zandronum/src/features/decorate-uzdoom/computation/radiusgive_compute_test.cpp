#include "radiusgive_compute.h"

#include <gtest/gtest.h>

namespace {

RadiusGiveCandidate Alive()
{
	RadiusGiveCandidate c = {};
	c.isAlive = true;
	c.filterPass = true;
	c.speciesPass = true;
	return c;
}

RadiusGiveCandidate Monster()
{
	RadiusGiveCandidate c = Alive();
	c.isMonster = true;
	c.isShootable = true;
	return c;
}

}

TEST(RadiusGiveCompute, ArgsNeedAnItemAKindARangeAndAMinimumBelowIt)
{
	EXPECT_TRUE(ComputeRadiusGiveArgsValid(true, kRgfMonsters, 128, 0));
	EXPECT_FALSE(ComputeRadiusGiveArgsValid(false, kRgfMonsters, 128, 0));
	EXPECT_FALSE(ComputeRadiusGiveArgsValid(true, kRgfCube | kRgfNoSight, 128, 0));
	EXPECT_FALSE(ComputeRadiusGiveArgsValid(true, kRgfMonsters, 0, 0));
	EXPECT_FALSE(ComputeRadiusGiveArgsValid(true, kRgfMonsters, 128, 128));
	EXPECT_TRUE(ComputeRadiusGiveArgsValid(true, kRgfItems, 128, 64));
	EXPECT_TRUE(ComputeRadiusGiveArgsValid(true, kRgfKilled, 128, 0));
}

TEST(RadiusGiveCompute, SelfReceivesOnlyWithGiveSelfAndSkipsEveryFilter)
{
	RadiusGiveCandidate self = Alive();
	self.isSelf = true;
	self.isMonster = true;
	self.isTarget = true;
	self.filterPass = false;
	self.speciesPass = false;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters, self));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfGiveSelf | kRgfNoTarget, self));
	self.isAlive = false;
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfGiveSelf, self));
}

TEST(RadiusGiveCompute, SpectatorsNeverReceive)
{
	RadiusGiveCandidate c = Alive();
	c.isPlayer = c.isPlayerPawn = c.isSpectator = true;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfPlayers, c));
	c.isSelf = true;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfGiveSelf, c));
}

TEST(RadiusGiveCompute, MissilesNeedTheirFlagEvenWhenShootable)
{
	RadiusGiveCandidate c = Alive();
	c.isMissile = c.isShootable = true;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfObjects, c));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfMissiles, c));
}

TEST(RadiusGiveCompute, ItemsCorpsesAndKilledPassOnTheirOwnFlag)
{
	RadiusGiveCandidate item = {};
	item.isInventory = item.filterPass = item.speciesPass = true;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfObjects, item));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfItems, item));

	RadiusGiveCandidate corpse = Monster();
	corpse.isAlive = false;
	corpse.isCorpse = true;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters, corpse));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfCorpses, corpse));

	RadiusGiveCandidate killed = Monster();
	killed.isAlive = false;
	killed.isKilled = true;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfCorpses, killed));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfKilled, killed));
}

TEST(RadiusGiveCompute, LivingKindsSplitPlayersVoodooMonstersAndObjects)
{
	RadiusGiveCandidate player = Alive();
	player.isPlayer = player.isPlayerPawn = player.isShootable = true;
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfPlayers, player));
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfVoodoo | kRgfObjects, player));

	RadiusGiveCandidate voodoo = player;
	voodoo.isPlayerPawn = false;
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfVoodoo, voodoo));
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfPlayers, voodoo));

	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfMonsters, Monster()));
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfObjects, Monster()));

	RadiusGiveCandidate barrel = Alive();
	barrel.isShootable = true;
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfObjects, barrel));
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters, barrel));

	RadiusGiveCandidate decoration = Alive();
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfObjects, decoration));
}

TEST(RadiusGiveCompute, FilterAndSpeciesBothPassUnlessEither)
{
	RadiusGiveCandidate c = Monster();
	c.speciesPass = false;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters, c));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfEither, c));
	c.filterPass = false;
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfEither, c));
}

TEST(RadiusGiveCompute, PointerExclusionsBlockAnyMatchUnlessInclusive)
{
	RadiusGiveCandidate c = Monster();
	c.isTarget = c.isTracer = true;
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfNoMaster, c));
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfNoTarget, c));
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfNoTracer, c));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfNoTarget | kRgfInclusive, c));
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfNoTarget | kRgfNoTracer | kRgfInclusive, c));
	c.isMaster = true;
	EXPECT_TRUE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfNoTarget | kRgfNoTracer | kRgfInclusive, c));
	EXPECT_FALSE(ComputeRadiusGiveCandidate(kRgfMonsters | kRgfNoTarget | kRgfNoTracer | kRgfNoMaster | kRgfInclusive, c));
}

TEST(RadiusGiveCompute, SphereKeepsBetweenMinimumAndRange)
{
	EXPECT_TRUE(ComputeRadiusGiveInRange(0, 30, 40, 0, 50, 0));
	EXPECT_FALSE(ComputeRadiusGiveInRange(0, 30, 40, 1, 50, 0));
	EXPECT_TRUE(ComputeRadiusGiveInRange(0, 0, 0, 0, 50, 0));
	EXPECT_FALSE(ComputeRadiusGiveInRange(0, 10, 0, 0, 50, 20));
	EXPECT_TRUE(ComputeRadiusGiveInRange(0, 20, 0, 0, 50, 20));
}

TEST(RadiusGiveCompute, CubeExcludesOnlyThingsInsideTheInnerCube)
{
	EXPECT_TRUE(ComputeRadiusGiveInRange(kRgfCube, 50, -50, 50, 50, 0));
	EXPECT_FALSE(ComputeRadiusGiveInRange(kRgfCube, 51, 0, 0, 50, 0));
	EXPECT_FALSE(ComputeRadiusGiveInRange(kRgfCube, 0, -51, 0, 50, 0));
	EXPECT_FALSE(ComputeRadiusGiveInRange(kRgfCube, 0, 0, 51, 50, 0));
	EXPECT_FALSE(ComputeRadiusGiveInRange(kRgfCube, 5, 5, 5, 50, 20));
	EXPECT_TRUE(ComputeRadiusGiveInRange(kRgfCube, 30, 5, 5, 50, 20));
	EXPECT_TRUE(ComputeRadiusGiveInRange(kRgfCube, 5, 30, 5, 50, 20));
	EXPECT_TRUE(ComputeRadiusGiveInRange(kRgfCube, 5, 5, 30, 50, 20));
}

TEST(RadiusGiveCompute, LimitStopsAfterThatManyGiftsAndZeroIsUnlimited)
{
	EXPECT_TRUE(ComputeRadiusGiveMore(100, 0));
	EXPECT_TRUE(ComputeRadiusGiveMore(100, -1));
	EXPECT_TRUE(ComputeRadiusGiveMore(1, 2));
	EXPECT_FALSE(ComputeRadiusGiveMore(2, 2));
}
