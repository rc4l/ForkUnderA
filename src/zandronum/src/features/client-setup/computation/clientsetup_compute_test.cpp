// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/client-setup/computation/clientsetup_compute.h"

using namespace zx::clientsetup;

namespace {

// [Doruk-Aksoy] Frames by kind: zero-tic falling through, timed, flowing, another label's start, and an ancestor's.
const SetupFrame kZero = { false, false, false, false };
const SetupFrame kTimed = { true, false, false, false };
const SetupFrame kFlow = { false, true, false, false };
const SetupFrame kLabel = { false, false, true, false };
const SetupFrame kInherited = { false, true, false, true };

}

TEST(ClientSetupWalk, NothingWithoutFrames)
{
	const SetupWalk none = ComputeSetupWalk(nullptr, 3);
	EXPECT_EQ(none.frames, 0);
	EXPECT_TRUE(none.bOwnsFrames);
	const SetupFrame one[] = { kFlow };
	EXPECT_EQ(ComputeSetupWalk(one, 0).frames, 0);
	EXPECT_EQ(ComputeSetupWalk(one, -1).frames, 0);
}

TEST(ClientSetupWalk, StopEndsOnItsFrame)
{
	// [Doruk-Aksoy] TNT1 A 0 Act Stop: the one frame runs.
	const SetupFrame frames[] = { kFlow, kZero };
	const SetupWalk walk = ComputeSetupWalk(frames, 2);
	EXPECT_EQ(walk.frames, 1);
	EXPECT_TRUE(walk.bOwnsFrames);
}

TEST(ClientSetupWalk, ZeroTicFramesRunUpToATimedOne)
{
	const SetupFrame frames[] = { kZero, kZero, kTimed, kZero };
	EXPECT_EQ(ComputeSetupWalk(frames, 4).frames, 3);
}

TEST(ClientSetupWalk, AnotherLabelEndsItBeforeItsFrame)
{
	const SetupFrame frames[] = { kZero, kLabel, kTimed };
	const SetupWalk walk = ComputeSetupWalk(frames, 3);
	EXPECT_EQ(walk.frames, 1);
	EXPECT_TRUE(walk.bOwnsFrames);
}

TEST(ClientSetupWalk, ASharedFirstFrameRunsButIsNotOwned)
{
	const SetupFrame frames[] = { { false, true, true, false } };
	const SetupWalk walk = ComputeSetupWalk(frames, 1);
	EXPECT_EQ(walk.frames, 1);
	EXPECT_FALSE(walk.bOwnsFrames);
}

TEST(ClientSetupWalk, OpenEndedFramesStopAtTheirCount)
{
	const SetupFrame frames[] = { kZero, kZero };
	EXPECT_EQ(ComputeSetupWalk(frames, 2).frames, 2);
}

TEST(ClientSetupWalk, NeverPastTheMostFrames)
{
	SetupFrame frames[kMaxFrames + 4];
	for (SetupFrame &f : frames)
		f = kZero;
	EXPECT_EQ(ComputeSetupWalk(frames, kMaxFrames + 4).frames, kMaxFrames);
}

TEST(ClientSetupWalk, MarksOnlyTheClassesOwnFramesOfAnOwnedWalk)
{
	const SetupWalk owned = { 1, true }, shared = { 1, false };
	EXPECT_TRUE(ComputeMarksFrame(owned, kFlow));
	EXPECT_FALSE(ComputeMarksFrame(owned, kInherited));
	EXPECT_FALSE(ComputeMarksFrame(shared, kFlow));
	EXPECT_FALSE(ComputeMarksFrame(shared, kInherited));
}

TEST(ClientSetupAtFirstTick, ADedicatedServerNeverRunsIt)
{
	EXPECT_EQ(ComputeSetupAtFirstTick(true, false, false, false), kRunNone);
	EXPECT_EQ(ComputeSetupAtFirstTick(true, false, false, true), kRunNone);
}

TEST(ClientSetupAtFirstTick, SinglePlayerRunsEveryActor)
{
	EXPECT_EQ(ComputeSetupAtFirstTick(false, false, false, false), kRunAll);
	EXPECT_EQ(ComputeSetupAtFirstTick(false, false, false, true), kRunAll);
}

TEST(ClientSetupAtFirstTick, AClientRunsOnlyItsOwnCopies)
{
	EXPECT_EQ(ComputeSetupAtFirstTick(false, true, false, false), kRunAll);
	EXPECT_EQ(ComputeSetupAtFirstTick(false, true, true, false), kRunNone);
	EXPECT_EQ(ComputeSetupAtFirstTick(false, true, false, true), kRunNone);
}
