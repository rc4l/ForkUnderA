// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-blocks/computation/blocks_compute.h"

#include <gtest/gtest.h>

#include <cstring>

using namespace zx::decorateblocks;

TEST(BlockLoopStep, BreakLeavesQuietlyAndContinueLoops)
{
	const LoopStep brk = ComputeLoopStep(kBlockBreak);
	EXPECT_TRUE(brk.leave);
	EXPECT_EQ(kBlockNext, brk.pass);
	EXPECT_FALSE(ComputeLoopStep(kBlockContinue).leave);
	EXPECT_FALSE(ComputeLoopStep(kBlockNext).leave);
}

TEST(BlockLoopStep, AReturnOrAStopGoesOnOutOfTheLoop)
{
	for (BlockSignal s : { kBlockReturn, kBlockStop })
	{
		const LoopStep step = ComputeLoopStep(s);
		EXPECT_TRUE(step.leave);
		EXPECT_EQ(s, step.pass);
	}
}

TEST(BlockLoopBudget, SpendsEachRoundThenRefuses)
{
	int remaining = 2;
	EXPECT_TRUE(ComputeLoopBudgetSpend(remaining));
	EXPECT_TRUE(ComputeLoopBudgetSpend(remaining));
	EXPECT_EQ(0, remaining);
	EXPECT_FALSE(ComputeLoopBudgetSpend(remaining));
	EXPECT_EQ(0, remaining) << "a spent budget stays spent";
	remaining = -1;
	EXPECT_FALSE(ComputeLoopBudgetSpend(remaining));
	EXPECT_GT(kBlockLoopBudget, 100000) << "room for any loop a mod means";
}

TEST(BlockTakesJump, AsAJumpOnTheServerOrForAClientSideActor)
{
	EXPECT_TRUE(ComputeBlockTakesJump(false, false, false)) << "the server";
	EXPECT_FALSE(ComputeBlockTakesJump(true, false, false)) << "a client waits for the server's jump";
	EXPECT_TRUE(ComputeBlockTakesJump(true, true, false)) << "a client-side actor jumps where it lives";
	EXPECT_TRUE(ComputeBlockTakesJump(true, false, true)) << "a call's own gate let the jump through";
}

TEST(BlockChainResult, AsUZDoomsCallStateChain)
{
	EXPECT_TRUE(ComputeChainResult(kReturnNothing, false)) << "a block that returns nothing succeeds";
	EXPECT_FALSE(ComputeChainResult(kReturnState, true)) << "a jump never counts as success";
	EXPECT_TRUE(ComputeChainResult(kReturnValue, true));
	EXPECT_FALSE(ComputeChainResult(kReturnValue, false));
}

TEST(BlockFieldWriteHint, NamesTheSetterWhateverTheCase)
{
	EXPECT_STREQ("A_SetSpeed", ComputeFieldWriteHint("speed"));
	EXPECT_STREQ("A_SetSpeed", ComputeFieldWriteHint("SPEED"));
	EXPECT_STREQ("A_ChangeVelocity", ComputeFieldWriteHint("VelZ"));
	EXPECT_STREQ("A_SetSize", ComputeFieldWriteHint("radius"));
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("waterlevel")) << "a field no action writes";
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("speeds")) << "a longer name";
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("spee")) << "a shorter name";
	EXPECT_EQ(nullptr, ComputeFieldWriteHint(nullptr));
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("angle")) << "a field a block may assign";
}

TEST(BlockNativeField, NamesEachAssignableFieldWhateverTheCase)
{
	EXPECT_EQ(kNativeFieldAngle, ComputeNativeField("angle"));
	EXPECT_EQ(kNativeFieldPitch, ComputeNativeField("Pitch"));
	EXPECT_EQ(kNativeFieldRoll, ComputeNativeField("ROLL"));
	EXPECT_EQ(kNativeFieldAlpha, ComputeNativeField("alpha"));
	EXPECT_EQ(kNativeFieldScaleX, ComputeNativeField("scaleX"));
	EXPECT_EQ(kNativeFieldScaleY, ComputeNativeField("ScaleY"));
	EXPECT_EQ(kNativeFieldNone, ComputeNativeField("speed")) << "a field written only by its action";
	EXPECT_EQ(kNativeFieldNone, ComputeNativeField(nullptr));
}

TEST(BlockCallReturnsState, OnlyUZDoomsStateReturningActions)
{
	EXPECT_TRUE(ComputeCallReturnsState("A_Jump", true));
	EXPECT_TRUE(ComputeCallReturnsState("A_JumpIfInventory", true));
	EXPECT_FALSE(ComputeCallReturnsState("A_Overlay", true)) << "a bool that sets the layer itself";
	EXPECT_FALSE(ComputeCallReturnsState("a_checkforresurrection", true)) << "names ignore case";
	EXPECT_FALSE(ComputeCallReturnsState("MBF21_JumpIfHealthBelow", true)) << "UZDoom's SetState in a void action";
	EXPECT_FALSE(ComputeCallReturnsState("A_Chase", true));
	EXPECT_FALSE(ComputeCallReturnsState("A_SpawnItemEx", false)) << "no state, no state back";
}

TEST(BlockSignedDegrees, TurnsTheUpperHalfNegative)
{
	EXPECT_DOUBLE_EQ(0, ComputeSignedDegrees(0));
	EXPECT_DOUBLE_EQ(179.5, ComputeSignedDegrees(179.5));
	EXPECT_DOUBLE_EQ(-180, ComputeSignedDegrees(180));
	EXPECT_DOUBLE_EQ(-10, ComputeSignedDegrees(350));
}
