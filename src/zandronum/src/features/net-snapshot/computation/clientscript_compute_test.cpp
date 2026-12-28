// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/clientscript_compute.h"

#include <gtest/gtest.h>

#include <cstddef>

using zx::netsnapshot::ComputeCosScriptCall;

TEST(CosScriptCall, AConstantClientSideNameIsCosmeticWithOrWithoutAMap)
{
	EXPECT_EQ(SNAPSCRIPT_OK, ComputeCosScriptCall(true, true, true, true));
	EXPECT_EQ(SNAPSCRIPT_OK, ComputeCosScriptCall(false, false, true, true));
}

TEST(CosScriptCall, AnotherOrComputedMapFailsFirst)
{
	EXPECT_EQ(SNAPSCRIPT_OTHERMAP, ComputeCosScriptCall(true, false, true, true));
	EXPECT_EQ(SNAPSCRIPT_OTHERMAP, ComputeCosScriptCall(true, false, false, false));
}

TEST(CosScriptCall, AComputedNameFailsBeforeTheScriptIsLookedAt)
{
	EXPECT_EQ(SNAPSCRIPT_COMPUTED, ComputeCosScriptCall(true, true, false, true));
	EXPECT_EQ(SNAPSCRIPT_COMPUTED, ComputeCosScriptCall(false, false, false, false));
}

TEST(CosScriptCall, AServerScriptFails)
{
	EXPECT_EQ(SNAPSCRIPT_SERVER, ComputeCosScriptCall(true, true, true, false));
	EXPECT_EQ(SNAPSCRIPT_SERVER, ComputeCosScriptCall(false, true, true, false));
}

namespace {

using zx::netsnapshot::ComputeMirrorEntryRun;
using zx::netsnapshot::SnapEntryFacts;
using zx::netsnapshot::SnapEntryRun;

// [Doruk-Aksoy] A chain that lands on a 35-tic state with `left` tics left, on a record `age` tics old at tic 1000.
SnapEntryFacts Landed(int left, int age)
{
	SnapEntryFacts f = { true, 35, left, age, 1000, false, -1 };
	return f;
}

} // namespace

TEST(MirrorEntryRun, AChainEnteredWithinTheWindowRunsAndNamesItsEntryTic)
{
	const SnapEntryRun run = ComputeMirrorEntryRun(Landed(33, 3), 8);
	EXPECT_TRUE(run.bRuns);
	EXPECT_EQ(1000 - 3 - 2, run.entryTic);
	// [Doruk-Aksoy] Right at the window's edge it still runs, a tic past it not.
	EXPECT_TRUE(ComputeMirrorEntryRun(Landed(30, 3), 8).bRuns);
	EXPECT_FALSE(ComputeMirrorEntryRun(Landed(29, 3), 8).bRuns);
	EXPECT_EQ(-1, ComputeMirrorEntryRun(Landed(29, 3), 8).entryTic);
}

TEST(MirrorEntryRun, AStateNotReachedFromTheEntryNeverRuns)
{
	SnapEntryFacts f = Landed(35, 0);
	f.bLands = false;
	EXPECT_FALSE(ComputeMirrorEntryRun(f, 8).bRuns);
}

TEST(MirrorEntryRun, MoreTicsLeftThanItsDurationCountsAsJustEntered)
{
	// [Doruk-Aksoy] A random duration can leave more than the state's base tics.
	const SnapEntryRun run = ComputeMirrorEntryRun(Landed(40, 1), 8);
	EXPECT_TRUE(run.bRuns);
	EXPECT_EQ(999, run.entryTic);
}

TEST(MirrorEntryRun, AStateWithNoClockRunsOncePerIdAndClass)
{
	SnapEntryFacts f = Landed(255, 0);
	EXPECT_TRUE(ComputeMirrorEntryRun(f, 8).bRuns);
	EXPECT_EQ(-1, ComputeMirrorEntryRun(f, 8).entryTic);
	f.bSeen = true;
	EXPECT_FALSE(ComputeMirrorEntryRun(f, 8).bRuns);
	f = Landed(0, 0);
	f.stateTics = -1;
	EXPECT_TRUE(ComputeMirrorEntryRun(f, 8).bRuns);
	f.bSeen = true;
	EXPECT_FALSE(ComputeMirrorEntryRun(f, 8).bRuns);
}

TEST(MirrorEntryRun, ARecreatedMirrorSkipsTheEntryItsIdAlreadyRan)
{
	SnapEntryFacts f = Landed(33, 3);
	f.bSeen = true;
	f.lastEntryTic = 995;
	EXPECT_FALSE(ComputeMirrorEntryRun(f, 8).bRuns);
	// [Doruk-Aksoy] A tic off either way is the same entry seen through a different record.
	f.lastEntryTic = 994;
	EXPECT_FALSE(ComputeMirrorEntryRun(f, 8).bRuns);
	f.lastEntryTic = 996;
	EXPECT_FALSE(ComputeMirrorEntryRun(f, 8).bRuns);
	// [Doruk-Aksoy] Further apart it is a new actor on the reused id, as is one whose last entry kept no tic.
	f.lastEntryTic = 990;
	EXPECT_TRUE(ComputeMirrorEntryRun(f, 8).bRuns);
	f.lastEntryTic = 1000;
	EXPECT_TRUE(ComputeMirrorEntryRun(f, 8).bRuns);
	f.lastEntryTic = -1;
	EXPECT_TRUE(ComputeMirrorEntryRun(f, 8).bRuns);
}

using zx::netsnapshot::ComputeEntryPath;
using zx::netsnapshot::SnapEntryNode;

// [Doruk-Aksoy] A node that passes to next and names count jump targets from first.
static SnapEntryNode Node(int next, int first = 0, int count = 0, bool bWire = false)
{
	const SnapEntryNode n = { bWire, next, first, count };
	return n;
}

TEST(EntryPath, AZeroTicChainPassesToTheWire)
{
	const SnapEntryNode nodes[3] = { Node(1), Node(2), Node(-1, 0, 0, true) };
	int out[8];
	ASSERT_EQ(3, ComputeEntryPath(nodes, 3, NULL, 0, out, 8));
	EXPECT_EQ(0, out[0]);
	EXPECT_EQ(1, out[1]);
	EXPECT_EQ(2, out[2]);
	// [Doruk-Aksoy] The entry itself can be the wire.
	const SnapEntryNode alone[1] = { Node(-1, 0, 0, true) };
	EXPECT_EQ(1, ComputeEntryPath(alone, 1, NULL, 0, out, 8));
}

TEST(EntryPath, ATimedFramesJumpReachesTheWireItsPassCannot)
{
	// [Doruk-Aksoy] Spawn's TNT1 A 0, a timed A_Jump(256, "Go") that waits, Go's call, then the wire.
	const int jumps[1] = { 2 };
	const SnapEntryNode nodes[4] = { Node(1), Node(-1, 0, 1), Node(3), Node(-1, 0, 0, true) };
	int out[8];
	ASSERT_EQ(4, ComputeEntryPath(nodes, 4, jumps, 1, out, 8));
	EXPECT_EQ(1, out[1]);
	EXPECT_EQ(2, out[2]);
}

TEST(EntryPath, ThePassIsTriedBeforeAJumpAndALoopEnds)
{
	// [Doruk-Aksoy] Node 1 passes to the wire and names a jump to node 2, which also reaches it.
	const int jumps[1] = { 2 };
	const SnapEntryNode nodes[4] = { Node(1), Node(3, 0, 1), Node(3), Node(-1, 0, 0, true) };
	int out[8];
	ASSERT_EQ(3, ComputeEntryPath(nodes, 4, jumps, 1, out, 8));
	EXPECT_EQ(3, out[2]);
	// [Doruk-Aksoy] A jump back into the chain is walked once, and a chain that never lands gives none.
	const int back[1] = { 0 };
	const SnapEntryNode loop[2] = { Node(1), Node(0, 0, 1) };
	EXPECT_EQ(0, ComputeEntryPath(loop, 2, back, 1, out, 8));
}

TEST(EntryPath, AJumpNamedOutsideTheGraphOrPastTheListIsIgnored)
{
	const int jumps[2] = { -1, 9 };
	const SnapEntryNode nodes[2] = { Node(-1, 0, 3), Node(-1, 0, 0, true) };
	int out[8];
	EXPECT_EQ(0, ComputeEntryPath(nodes, 2, jumps, 2, out, 8));
	const int toWire[1] = { 1 };
	const SnapEntryNode later[2] = { Node(-1, 0, 2), Node(-1, 0, 0, true) };
	EXPECT_EQ(0, ComputeEntryPath(later, 2, toWire, 0, out, 8)) << "no jump list";
	EXPECT_EQ(2, ComputeEntryPath(later, 2, toWire, 1, out, 8)) << "the first named lands before the one past the list is read";
}

TEST(EntryPath, NoNodesOrNoRoomGiveNone)
{
	const SnapEntryNode nodes[3] = { Node(1), Node(2), Node(-1, 0, 0, true) };
	int out[8];
	EXPECT_EQ(0, ComputeEntryPath(NULL, 3, NULL, 0, out, 8));
	EXPECT_EQ(0, ComputeEntryPath(nodes, 0, NULL, 0, out, 8));
	EXPECT_EQ(0, ComputeEntryPath(nodes, 3, NULL, 0, NULL, 8));
	EXPECT_EQ(0, ComputeEntryPath(nodes, 3, NULL, 0, out, 0));
	EXPECT_EQ(0, ComputeEntryPath(nodes, 3, NULL, 0, out, 2)) << "a path longer than out holds";
}

using zx::netsnapshot::ComputeArgsVariadic;
using zx::netsnapshot::ComputeStateArgSlots;

TEST(StateArgSlots, AFixedListNamesEachStateLetterBySlot)
{
	// [Doruk-Aksoy] A_JumpIf(bool expression, state label), and one with an optional label last.
	int out[8];
	ASSERT_EQ(1, ComputeStateArgSlots("XL", 0, out, 8));
	EXPECT_EQ(1, out[0]);
	ASSERT_EQ(2, ComputeStateArgSlots("Lxl", 0, out, 8));
	EXPECT_EQ(0, out[0]);
	EXPECT_EQ(2, out[1]);
	EXPECT_EQ(0, ComputeStateArgSlots("Xi", 0, out, 8)) << "no state";
	EXPECT_FALSE(ComputeArgsVariadic("XL"));
}

TEST(StateArgSlots, AVariadicListRepeatsItsLastLetterAfterTheCountSlot)
{
	// [Doruk-Aksoy] A_Jump(int chance, state label, ...) with three labels: four arguments given, the labels in slots 2 to 4.
	int out[8];
	EXPECT_TRUE(ComputeArgsVariadic("XL+"));
	ASSERT_EQ(3, ComputeStateArgSlots("XL+", 4, out, 8));
	EXPECT_EQ(2, out[0]);
	EXPECT_EQ(4, out[2]);
	EXPECT_EQ(1, ComputeStateArgSlots("XL+", 4, out, 1)) << "out holds one";
	EXPECT_EQ(0, ComputeStateArgSlots("XL+", 0, out, 8)) << "no count";
	EXPECT_EQ(0, ComputeStateArgSlots("+", 3, out, 8)) << "no letter to repeat";
}

TEST(StateArgSlots, NoLettersOrNoRoomGiveNone)
{
	int out[2];
	EXPECT_FALSE(ComputeArgsVariadic(NULL));
	EXPECT_FALSE(ComputeArgsVariadic(""));
	EXPECT_EQ(0, ComputeStateArgSlots(NULL, 0, out, 2));
	EXPECT_EQ(0, ComputeStateArgSlots("L", 0, NULL, 2));
	EXPECT_EQ(0, ComputeStateArgSlots("", 0, out, 2));
}

using zx::netsnapshot::ComputeArgSlotCount;

TEST(ArgSlotCount, AFixedListFillsOneSlotALetterAndAVariadicOneItsCountAndArguments)
{
	EXPECT_EQ(2, ComputeArgSlotCount("XL", 0));
	EXPECT_EQ(2, ComputeArgSlotCount("XL", 9)) << "a fixed list ignores the given count";
	EXPECT_EQ(3, ComputeArgSlotCount("XL+", 2)) << "a chance and one label";
	EXPECT_EQ(5, ComputeArgSlotCount("XL+", 4)) << "a chance and three labels";
	EXPECT_EQ(1, ComputeArgSlotCount("XL+", 0)) << "the count slot alone";
	EXPECT_EQ(1, ComputeArgSlotCount("XL+", -1));
	EXPECT_EQ(0, ComputeArgSlotCount("", 3));
	EXPECT_EQ(0, ComputeArgSlotCount(NULL, 3));
}

using zx::netsnapshot::ComputeEntryFollowsJumps;

TEST(EntryFollowsJumps, ACopyAlwaysAndAMirrorOnlyWhereNoLegacyFrameGoes)
{
	EXPECT_TRUE(ComputeEntryFollowsJumps(true, 2, 3));
	EXPECT_TRUE(ComputeEntryFollowsJumps(false, 3, 3));
	EXPECT_FALSE(ComputeEntryFollowsJumps(false, 2, 3)) << "the legacy copy runs the frame the server's jump sends";
}
