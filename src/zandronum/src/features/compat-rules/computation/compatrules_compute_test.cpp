// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/compat-rules/computation/compatrules_compute.h"

#include <gtest/gtest.h>

using namespace zx::compatrules;

// [Doruk-Aksoy] A charging skull rising into the ceiling bounces down; under compat_nosoulceilbounce it keeps any fall but never turns a rise into one.
TEST(CompatRules, SkullCeiling)
{
	EXPECT_EQ(-5, ComputeSkullCeilingVelZ(5, true, false));
	EXPECT_EQ(0, ComputeSkullCeilingVelZ(-5, true, false));
	EXPECT_EQ(0, ComputeSkullCeilingVelZ(5, true, true));
	EXPECT_EQ(5, ComputeSkullCeilingVelZ(-5, true, true));
	EXPECT_EQ(0, ComputeSkullCeilingVelZ(5, false, true));
	EXPECT_EQ(-5, ComputeSkullCeilingVelZ(-5, false, false));
}

// [Doruk-Aksoy] Under compat_hitscanswitches only hitscans activate shootable switches.
TEST(CompatRules, HitscanSwitches)
{
	EXPECT_TRUE(ComputeImpactActivates(true, false));
	EXPECT_FALSE(ComputeImpactActivates(true, true));
	EXPECT_TRUE(ComputeImpactActivates(false, true));
	EXPECT_TRUE(ComputeRefusesProjectileSwitch(true, true, true, true));
	EXPECT_FALSE(ComputeRefusesProjectileSwitch(false, true, true, true));
	EXPECT_FALSE(ComputeRefusesProjectileSwitch(true, false, true, true));
	EXPECT_FALSE(ComputeRefusesProjectileSwitch(true, true, false, true));
	EXPECT_FALSE(ComputeRefusesProjectileSwitch(true, true, true, false));
}

// [Doruk-Aksoy] Projectiles use player teleports unless compat_monsterprojlines takes Doom II's rule instead.
TEST(CompatRules, MissileTeleport)
{
	EXPECT_TRUE(ComputeLetsMissileTeleport(true, true, true, true, false));
	EXPECT_FALSE(ComputeLetsMissileTeleport(true, true, true, true, true));
	EXPECT_FALSE(ComputeLetsMissileTeleport(false, true, true, true, false));
	EXPECT_FALSE(ComputeLetsMissileTeleport(true, false, true, true, false));
	EXPECT_FALSE(ComputeLetsMissileTeleport(true, true, false, true, false));
	EXPECT_FALSE(ComputeLetsMissileTeleport(true, true, true, false, false));
}

// [Doruk-Aksoy] Only doors, lifts and teleports, crossed by a monster's projectile, in Doom, under the flag.
TEST(CompatRules, MonsterProjLines)
{
	for (int special : { kDoorRaise, kPlatDownWaitUpStay, kPlatDownWaitUpStayLip, kTeleport, kTeleportNoFog, kTeleportLine })
	{
		EXPECT_TRUE(ComputeMonsterProjSpecial(special));
		EXPECT_TRUE(ComputeMonsterProjCrosses(false, true, true, true, false, special));
	}
	EXPECT_FALSE(ComputeMonsterProjSpecial(11));
	EXPECT_FALSE(ComputeMonsterProjCrosses(true, true, true, true, false, kDoorRaise));
	EXPECT_FALSE(ComputeMonsterProjCrosses(false, false, true, true, false, kDoorRaise));
	EXPECT_FALSE(ComputeMonsterProjCrosses(false, true, false, true, false, kDoorRaise));
	EXPECT_FALSE(ComputeMonsterProjCrosses(false, true, true, false, false, kDoorRaise));
	EXPECT_FALSE(ComputeMonsterProjCrosses(false, true, true, true, true, kDoorRaise));
	EXPECT_FALSE(ComputeMonsterProjCrosses(false, true, true, true, false, 11));
}

// [Doruk-Aksoy] Melee range has no height under +NOVERTICALMELEERANGE, compat_nopassover or compat_infinitemelee.
TEST(CompatRules, MeleeHeight)
{
	EXPECT_TRUE(ComputeMeleeChecksHeight(false, false, false));
	EXPECT_FALSE(ComputeMeleeChecksHeight(true, false, false));
	EXPECT_FALSE(ComputeMeleeChecksHeight(false, true, false));
	EXPECT_FALSE(ComputeMeleeChecksHeight(false, false, true));
}

// [Doruk-Aksoy] compat_boomuseblocking blocks use at every special line but those Boom marked PassUse.
TEST(CompatRules, UseBlocking)
{
	EXPECT_FALSE(ComputeUseBlocks(false, true, true, false));
	EXPECT_TRUE(ComputeUseBlocks(true, true, false, true));
	EXPECT_TRUE(ComputeUseBlocks(true, false, true, false));
	EXPECT_FALSE(ComputeUseBlocks(true, false, true, true));
	EXPECT_FALSE(ComputeUseBlocks(true, false, false, false));
	EXPECT_TRUE(ComputeStrictUse(true, false));
	EXPECT_TRUE(ComputeStrictUse(false, true));
	EXPECT_FALSE(ComputeStrictUse(false, false));
	EXPECT_TRUE(ComputeUsePassesThrough(true, false));
	EXPECT_TRUE(ComputeUsePassesThrough(false, true));
	EXPECT_FALSE(ComputeUsePassesThrough(false, false));
}

// [Doruk-Aksoy] PassUse is lost with the rest of a reserved-bit line's flags.
TEST(CompatRules, PassUse)
{
	EXPECT_TRUE(ComputePassUse(true, false, true));
	EXPECT_TRUE(ComputePassUse(true, true, false));
	EXPECT_FALSE(ComputePassUse(true, true, true));
	EXPECT_FALSE(ComputePassUse(false, false, false));
}

// [Doruk-Aksoy] MBF's pushers move sentient and shootable things; wind and currents still skip noclip, and no pusher moves a flying player.
TEST(CompatRules, PusherMoves)
{
	EXPECT_TRUE(ComputePusherMoves(true, false, false, false, false, false, true));
	EXPECT_FALSE(ComputePusherMoves(true, true, false, false, false, false, true));
	EXPECT_FALSE(ComputePusherMoves(false, false, true, true, false, false, true));
	EXPECT_TRUE(ComputePusherMoves(false, false, true, false, false, true, true));
	EXPECT_TRUE(ComputePusherMoves(false, false, false, true, false, true, true));
	EXPECT_FALSE(ComputePusherMoves(false, true, true, false, false, true, true));
	EXPECT_TRUE(ComputePusherMoves(false, true, true, false, false, true, false));
	EXPECT_FALSE(ComputePusherMoves(true, false, true, true, true, true, false));
	EXPECT_FALSE(ComputePusherMoves(false, false, false, false, false, true, false));
}

// [Doruk-Aksoy] ZDoom carries only scrolls past the stop speed but moves by the whole scroll.
TEST(CompatRules, ScrollCarryZDoom)
{
	const ScrollCarry fast = ComputeScrollCarry(10, 20, 10, 20, 100, -100, 9, -9, 50, 1000, false);
	EXPECT_EQ(19, fast.velx);
	EXPECT_EQ(11, fast.vely);
	EXPECT_EQ(19, fast.movex);
	EXPECT_EQ(11, fast.movey);
	EXPECT_TRUE(fast.scrollMove);
	const ScrollCarry slow = ComputeScrollCarry(10, 20, 10, 20, 30, 0, 3, 0, 50, 1000, false);
	EXPECT_EQ(10, slow.velx);
	EXPECT_EQ(40, slow.movex);
	EXPECT_EQ(20, slow.movey);
	EXPECT_FALSE(slow.scrollMove);
}

// [Doruk-Aksoy] Boom's strict carry adds any scroll to the velocity, clamps it and moves by it.
TEST(CompatRules, ScrollCarryStrict)
{
	const ScrollCarry slow = ComputeScrollCarry(10, 20, 10, 20, 30, 0, 3, 0, 50, 1000, true);
	EXPECT_EQ(13, slow.velx);
	EXPECT_EQ(20, slow.vely);
	EXPECT_EQ(13, slow.movex);
	EXPECT_EQ(20, slow.movey);
	EXPECT_TRUE(slow.scrollMove);
	const ScrollCarry clamped = ComputeScrollCarry(990, -990, 990, -990, 0, -100, 0, -20, 50, 1000, true);
	EXPECT_EQ(990, clamped.velx);
	EXPECT_EQ(-1000, clamped.vely);
	EXPECT_EQ(-1000, clamped.movey);
	const ScrollCarry high = ComputeScrollCarry(995, 0, 995, 0, 100, 0, 20, 0, 50, 1000, true);
	EXPECT_EQ(1000, high.velx);
	const ScrollCarry none = ComputeScrollCarry(5, 6, 5, 6, 0, 0, 0, 0, 50, 1, true);
	EXPECT_EQ(5, none.velx);
	EXPECT_EQ(6, none.movey);
	EXPECT_FALSE(none.scrollMove);
}

// [Doruk-Aksoy] Over deep water, ZDoom skips the scroller above the water; strict Boom skips it unless the thing is in the water.
TEST(CompatRules, ScrollAboveFloor)
{
	EXPECT_TRUE(ComputeScrollSkipsAboveFloor(false, 64, 0, 70));
	EXPECT_FALSE(ComputeScrollSkipsAboveFloor(false, 64, 0, 10));
	EXPECT_FALSE(ComputeScrollSkipsAboveFloor(false, 0, 64, 70));
	EXPECT_TRUE(ComputeScrollSkipsAboveFloor(true, 0, 64, 70));
	EXPECT_TRUE(ComputeScrollSkipsAboveFloor(true, 64, 0, 70));
	EXPECT_FALSE(ComputeScrollSkipsAboveFloor(true, 64, 0, 10));
}

// [Doruk-Aksoy] Strict Boom adds neighbouring scrollers for players too.
TEST(CompatRules, AveragesScrollers)
{
	EXPECT_TRUE(ComputeAveragesScrollers(false, true, true));
	EXPECT_TRUE(ComputeAveragesScrollers(false, false, false));
	EXPECT_FALSE(ComputeAveragesScrollers(false, false, true));
	EXPECT_FALSE(ComputeAveragesScrollers(true, true, false));
}

// [Doruk-Aksoy] A voodoo doll on a slow conveyor builds up speed under MBF21's rule only while its player moves.
TEST(CompatRules, StopsAtRest)
{
	EXPECT_TRUE(ComputeStopsAtRest(false, false, false, true, true));
	EXPECT_TRUE(ComputeStopsAtRest(true, false, false, false, false));
	EXPECT_FALSE(ComputeStopsAtRest(true, false, true, false, false));
	EXPECT_TRUE(ComputeStopsAtRest(true, true, true, true, false));
	EXPECT_TRUE(ComputeStopsAtRest(true, true, true, false, true));
	EXPECT_FALSE(ComputeStopsAtRest(true, true, true, true, true));
	EXPECT_TRUE(ComputeStopsAtRest(true, true, false, true, true));
}

// [Doruk-Aksoy] A +COMPATSOULCOUNT monster leaves the kill count only under compat_nocountlost.
TEST(CompatRules, CountsAsKill)
{
	EXPECT_TRUE(ComputeCountsAsKill(true, false, false, true));
	EXPECT_TRUE(ComputeCountsAsKill(true, false, true, false));
	EXPECT_FALSE(ComputeCountsAsKill(true, false, true, true));
	EXPECT_FALSE(ComputeCountsAsKill(true, true, false, false));
	EXPECT_FALSE(ComputeCountsAsKill(false, false, false, false));
}
