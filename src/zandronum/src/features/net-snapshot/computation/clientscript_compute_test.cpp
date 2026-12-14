// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/clientscript_compute.h"

#include <gtest/gtest.h>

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
