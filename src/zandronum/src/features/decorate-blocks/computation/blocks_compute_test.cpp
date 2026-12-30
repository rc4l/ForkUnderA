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

TEST(BlockLoopJumpError, OutsideALoopAsUZDoomRefusesIt)
{
	EXPECT_STREQ("'break' outside of a loop", ComputeLoopJumpError(kBlockBreak, 0));
	EXPECT_STREQ("'continue' outside of a loop", ComputeLoopJumpError(kBlockContinue, 0));
	EXPECT_EQ(nullptr, ComputeLoopJumpError(kBlockBreak, 1));
	EXPECT_EQ(nullptr, ComputeLoopJumpError(kBlockContinue, 2)) << "an inner loop's";
}

TEST(BlockIfDropped, OnlyWhenBothSidesAreEmptyAsUZDoomFoldsIt)
{
	EXPECT_TRUE(ComputeIfDropped(0, false, false, 0)) << "if (x) { }";
	EXPECT_TRUE(ComputeIfDropped(0, true, false, 0)) << "if (x) { } else { }";
	EXPECT_FALSE(ComputeIfDropped(1, false, false, 0));
	EXPECT_FALSE(ComputeIfDropped(0, true, false, 2)) << "an else with statements";
	EXPECT_FALSE(ComputeIfDropped(0, true, true, 0)) << "an else-if is a statement whatever it holds";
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

TEST(BlockReturnsAgree, EveryReturnGivesOneKindAsUZDoomDemands)
{
	const BlockReturn states[] = { kReturnState, kReturnState };
	EXPECT_TRUE(ComputeReturnsAgree(states, 2));
	const BlockReturn offTheEnd[] = { kReturnState, kReturnNothing };
	EXPECT_FALSE(ComputeReturnsAgree(offTheEnd, 2)) << "a state on one path, the end reached on another";
	const BlockReturn bare[] = { kReturnNothing, kReturnState, kReturnState };
	EXPECT_FALSE(ComputeReturnsAgree(bare, 3)) << "a bare return beside a state";
	const BlockReturn values[] = { kReturnValue, kReturnState };
	EXPECT_FALSE(ComputeReturnsAgree(values, 2));
	const BlockReturn nothing[] = { kReturnNothing, kReturnNothing };
	EXPECT_TRUE(ComputeReturnsAgree(nothing, 2));
	EXPECT_TRUE(ComputeReturnsAgree(nothing, 1));
	EXPECT_TRUE(ComputeReturnsAgree(nullptr, 0)) << "a block with no return";
}

TEST(BlockFieldWriteHint, NamesTheSetterWhateverTheCase)
{
	EXPECT_STREQ("A_Warp", ComputeFieldWriteHint("x"));
	EXPECT_STREQ("A_Warp", ComputeFieldWriteHint("Z"));
	EXPECT_STREQ("A_ChangeVelocity", ComputeFieldWriteHint("VelZ"));
	EXPECT_STREQ("A_SetSize", ComputeFieldWriteHint("radius"));
	EXPECT_STREQ("Thing_ChangeTID", ComputeFieldWriteHint("TID"));
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("waterlevel")) << "a field no action writes";
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("radiuss")) << "a longer name";
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("radiu")) << "a shorter name";
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("speed")) << "a field a block writes itself";
	EXPECT_EQ(nullptr, ComputeFieldWriteHint(nullptr));
	EXPECT_EQ(nullptr, ComputeFieldWriteHint("angle")) << "a field a block may assign";
}

// [Doruk-Aksoy] speed, gravity and the other members UZDoom lets a block write were load errors here, which stopped a mod using them.
TEST(BlockFieldWrite, UZDoomsWritableMembersAreWrittenAndSentWithTheirCommand)
{
	EXPECT_EQ(kFieldWritable, ComputeFieldWrite("speed").access);
	EXPECT_EQ(kSendSpeed, ComputeFieldWrite("Speed").send);
	EXPECT_EQ(kSendFriction, ComputeFieldWrite("friction").send);
	EXPECT_EQ(kSendMaxStepHeight, ComputeFieldWrite("MaxStepHeight").send);
	EXPECT_EQ(kSendMaxDropOffHeight, ComputeFieldWrite("maxdropoffheight").send);
	EXPECT_EQ(kSendThruBits, ComputeFieldWrite("ThruBits").send);
	EXPECT_EQ(kSendHealth, ComputeFieldWrite("health").send);
	EXPECT_EQ(kSendSpecial, ComputeFieldWrite("special").send);
	EXPECT_EQ(kSendArgs, ComputeFieldWrite("args").send);
	EXPECT_EQ(kSendTics, ComputeFieldWrite("tics").send);
	EXPECT_EQ(kSendReactionTime, ComputeFieldWrite("ReactionTime").send);
	EXPECT_EQ(kSendGravity, ComputeFieldWrite("gravity").send);
	EXPECT_EQ(kSendFloorClip, ComputeFieldWrite("floorclip").send);
	EXPECT_EQ(kSendHeight, ComputeFieldWrite("height").send);
	EXPECT_EQ(kSendBounceFactor, ComputeFieldWrite("BounceFactor").send);
	EXPECT_EQ(kSendWallBounceFactor, ComputeFieldWrite("wallbouncefactor").send);
}

// [Doruk-Aksoy] A field only the server's playsim reads needs no command, since no client acts on it.
TEST(BlockFieldWrite, AServerOnlyMemberIsWrittenAndNotSent)
{
	for (const char *field : { "mass", "score", "accuracy", "stamina", "threshold", "PainThreshold", "FloatSpeed", "bouncecount", "DamageFactor" })
	{
		EXPECT_EQ(kFieldWritable, ComputeFieldWrite(field).access) << field;
		EXPECT_EQ(kSendNone, ComputeFieldWrite(field).send) << field;
	}
}

// [Doruk-Aksoy] UZDoom refuses a write of its read-only members, and of names it has no member for.
TEST(BlockFieldWrite, ReadOnlyAndUnknownMembersAreRefused)
{
	for (const char *field : { "x", "VelZ", "momy", "radius", "DefThreshold", "damage", "waterlevel", "tid", "TIDtoHate" })
		EXPECT_EQ(kFieldReadOnly, ComputeFieldWrite(field).access) << field;
	EXPECT_EQ(kFieldNotAssignable, ComputeFieldWrite("BurrowDepth").access) << "this engine's own feature state";
	EXPECT_EQ(kFieldNotAssignable, ComputeFieldWrite("speeds").access);
	EXPECT_EQ(kFieldNotAssignable, ComputeFieldWrite(nullptr).access);
	EXPECT_EQ(kSendNone, ComputeFieldWrite("x").send);
}

TEST(BlockNativeField, NamesEachAssignableFieldWhateverTheCase)
{
	EXPECT_EQ(kNativeFieldAngle, ComputeNativeField("angle"));
	EXPECT_EQ(kNativeFieldPitch, ComputeNativeField("Pitch"));
	EXPECT_EQ(kNativeFieldRoll, ComputeNativeField("ROLL"));
	EXPECT_EQ(kNativeFieldAlpha, ComputeNativeField("alpha"));
	EXPECT_EQ(kNativeFieldScaleX, ComputeNativeField("scaleX"));
	EXPECT_EQ(kNativeFieldScaleY, ComputeNativeField("ScaleY"));
	EXPECT_EQ(kNativeFieldNone, ComputeNativeField("speed")) << "a member written as it is, not through a setter";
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
	EXPECT_FALSE(ComputeCallReturnsState("A_fua_Chase", true));
	EXPECT_FALSE(ComputeCallReturnsState("A_SpawnItemEx", false)) << "no state, no state back";
}

TEST(BlockResolved, NeedsItsStatementsAndNoErrorReportedMeanwhile)
{
	EXPECT_TRUE(ComputeBlockResolved(true, 0, 0));
	EXPECT_TRUE(ComputeBlockResolved(true, 3, 3)) << "errors before the block are not its own";
	EXPECT_FALSE(ComputeBlockResolved(true, 0, 1)) << "an unknown name reports an error and resolves to 0";
	EXPECT_FALSE(ComputeBlockResolved(false, 0, 0));
}

TEST(BlockSignedDegrees, TurnsTheUpperHalfNegative)
{
	EXPECT_DOUBLE_EQ(0, ComputeSignedDegrees(0));
	EXPECT_DOUBLE_EQ(179.5, ComputeSignedDegrees(179.5));
	EXPECT_DOUBLE_EQ(-180, ComputeSignedDegrees(180));
	EXPECT_DOUBLE_EQ(-10, ComputeSignedDegrees(350));
}

// [Doruk-Aksoy] A loop's speed += 1 fifty times sends speed once, with the value it ended at.
TEST(BlockPendingWrites, AMemberWrittenOftenIsNotedOnceWithItsFirstValue)
{
	std::vector<PendingWrite> list;
	int actor = 0, speed = 0, gravity = 0;
	ComputeNotePendingWrite(list, &actor, &speed, false, kSendSpeed, 8);
	ComputeNotePendingWrite(list, &actor, &speed, false, kSendSpeed, 9);
	ComputeNotePendingWrite(list, &actor, &gravity, false, kSendGravity, 1);
	ASSERT_EQ(2u, list.size());
	EXPECT_EQ(8, list[0].before);
	EXPECT_EQ(8, list[0].after) << "unchanged until the blocks are done";
	EXPECT_FALSE(list[0].gone);
	EXPECT_FALSE(list[0].isFixed);
}

// [Doruk-Aksoy] Two args of one actor go as one SetThingArguments; a member set back to where it was, or on an actor destroyed meanwhile, goes as none.
TEST(BlockPendingWrites, EachActorAndCommandIsSentOnceAndOnlyForAChange)
{
	int a = 0, b = 0, arg0 = 0, arg1 = 0, speedA = 0, speedB = 0, height = 0;
	std::vector<PendingWrite> list;
	ComputeNotePendingWrite(list, &a, &arg0, false, kSendArgs, 0);
	ComputeNotePendingWrite(list, &a, &arg1, false, kSendArgs, 0);
	ComputeNotePendingWrite(list, &a, &speedA, false, kSendSpeed, 8);
	ComputeNotePendingWrite(list, &b, &speedB, false, kSendSpeed, 8);
	ComputeNotePendingWrite(list, &b, &height, false, kSendHeight, 56);
	ComputeNotePendingWrite(list, &b, &a, false, kSendNone, 1);
	list[0].after = 5;
	list[1].after = 6;
	list[2].after = 8;
	list[3].after = 12;
	list[4].after = 60;
	list[4].gone = true;
	list[5].after = 2;
	const std::vector<std::pair<const void *, FieldSend>> sends = ComputeChangedSends(list);
	ASSERT_EQ(2u, sends.size());
	EXPECT_EQ(&a, sends[0].first);
	EXPECT_EQ(kSendArgs, sends[0].second);
	EXPECT_EQ(&b, sends[1].first);
	EXPECT_EQ(kSendSpeed, sends[1].second);
}
