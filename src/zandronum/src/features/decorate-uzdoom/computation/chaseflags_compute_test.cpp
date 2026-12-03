// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>
#include "chaseflags_compute.h"

using namespace zx::decorateuzdoom;

TEST(ChaseRules, NoFlagsChaseAsEver)
{
	const ChaseRules r = ComputeChaseRules(0);
	EXPECT_TRUE(r.faceMoveDir);
	EXPECT_TRUE(r.randomTurn);
	EXPECT_TRUE(r.turnWhenBlocked);
	EXPECT_TRUE(r.postAttackTurn);
	EXPECT_FALSE(r.resetMoveCount);
	EXPECT_TRUE(r.lookAllAround);
	EXPECT_FALSE(r.wanderWhenIdle);
}

TEST(ChaseRules, TheOldFlagsChangeNoRule)
{
	const ChaseRules r = ComputeChaseRules(kChfFastChase | kChfNoPlayActive | kChfNightmareFast | kChfResurrect | kChfDontMove);
	EXPECT_TRUE(r.faceMoveDir && r.randomTurn && r.turnWhenBlocked && r.postAttackTurn && r.lookAllAround);
	EXPECT_FALSE(r.resetMoveCount || r.wanderWhenIdle);
}

TEST(ChaseRules, EachTurnFlagDropsItsTurn)
{
	EXPECT_FALSE(ComputeChaseRules(kChfNoDirectionTurn).faceMoveDir);
	EXPECT_FALSE(ComputeChaseRules(kChfNoRandomTurn).randomTurn);
	EXPECT_TRUE(ComputeChaseRules(kChfNoRandomTurn).turnWhenBlocked);
	EXPECT_FALSE(ComputeChaseRules(kChfNoPostAttackTurn).postAttackTurn);
	EXPECT_FALSE(ComputeChaseRules(kChfNoPostAttackTurn).resetMoveCount);
}

TEST(ChaseRules, StopIfBlockedKeepsTheDirectionAndRollsTheMoveCount)
{
	// [Doruk-Aksoy] As UZDoom's A_DoChase: a blocked step turns nothing, nor does an attack, which rolls the move count instead.
	const ChaseRules r = ComputeChaseRules(kChfStopIfBlocked);
	EXPECT_FALSE(r.turnWhenBlocked);
	EXPECT_FALSE(r.postAttackTurn);
	EXPECT_TRUE(r.resetMoveCount);
	EXPECT_TRUE(r.randomTurn);
}

TEST(ChaseRules, DontIdleWandersAndDontLookAllAroundLooksAhead)
{
	EXPECT_TRUE(ComputeChaseRules(kChfDontIdle).wanderWhenIdle);
	EXPECT_FALSE(ComputeChaseRules(kChfDontLookAllAround).lookAllAround);
	const ChaseRules turnless = ComputeChaseRules(kChfNoRandomTurn | kChfNoPostAttackTurn | kChfStopIfBlocked);	// UZDoom's CHF_DONTTURN
	EXPECT_FALSE(turnless.randomTurn || turnless.turnWhenBlocked || turnless.postAttackTurn);
}
