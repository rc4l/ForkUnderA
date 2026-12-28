// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/actor-hold/computation/hold_compute.h"

using namespace zx::actorhold;

namespace {

const HoldTarget kMonster = { true, false, true, true };

// [Doruk-Aksoy] A frame of a made-up class, in a table as DECORATE's are.
struct Frame
{
	StateFace face;
	int next;
};

const Look kOwn = { 7, 1 };
const int kSarg = 20, kEmpty = 0, kMissing = 99;

StateFace Shows(int sprite, int frame, bool lasts = true) { return { { sprite, frame }, false, false, lasts }; }

// [Doruk-Aksoy] The pose found from the first of `frames`, {-1, -1} for none.
template <int N>
Look PoseOf(const Frame (&frames)[N])
{
	Look out = { -1, -1 };
	const bool found = ComputePoseLook(&frames[0], kOwn, [&](const Frame *f) { return f->next < 0 ? nullptr : &frames[f->next]; },
		[](const Frame *f) { return f->face; }, [](const Look &l) { return l.sprite != kEmpty && l.sprite != kMissing; }, out);
	EXPECT_EQ(found, out.sprite != -1);
	return out;
}

void ExpectLook(const Look &got, int sprite, int frame)
{
	EXPECT_EQ(got.sprite, sprite);
	EXPECT_EQ(got.frame, frame);
}

}

TEST(ActorHold, TheFunctionNumbersAreTheOnesCompiledScriptsHold)
{
	EXPECT_EQ(kHoldActor, 24223);
	EXPECT_EQ(kGetActorHold, 24224);
	EXPECT_EQ(kGetStateSprite, 24225);
	EXPECT_EQ(kGetStateFrame, 24226);
}

TEST(ActorHold, TakesForALiveMonsterOwnedHere)
{
	EXPECT_TRUE(ComputeHoldTakes(kMonster, 70));
	EXPECT_TRUE(ComputeHoldTakes(kMonster, 0));
	EXPECT_TRUE(ComputeHoldTakes(kMonster, -1));
	EXPECT_FALSE(ComputeHoldTakes(kMonster, -2));
}

TEST(ActorHold, RefusesNoActorAPawnACorpseAndAServersActor)
{
	EXPECT_FALSE(ComputeHoldTakes({ false, false, true, true }, 70));
	EXPECT_FALSE(ComputeHoldTakes({ true, true, true, true }, 70));
	EXPECT_FALSE(ComputeHoldTakes({ true, false, false, true }, 70));
	EXPECT_FALSE(ComputeHoldTakes({ true, false, true, false }, 70));
}

TEST(ActorHold, SkipsExactlyItsStepsThenLetsTheNextRun)
{
	int left = 3, skipped = 0;
	for (; skipped < 10; ++skipped)
	{
		const HoldStep step = ComputeHoldStep(left);
		left = step.left;
		if (step.ends)
			break;
	}
	EXPECT_EQ(skipped, 3);
}

TEST(ActorHold, AHoldWithNoCountNeverEndsByItself)
{
	const HoldStep step = ComputeHoldStep(kHeldUntilReleased);
	EXPECT_EQ(step.left, kHeldUntilReleased);
	EXPECT_FALSE(step.ends);
}

TEST(ActorHold, LeftReadsZeroUnlessHeldAndMinusOneWithNoCount)
{
	EXPECT_EQ(ComputeHoldLeft(false, 12), 0);
	EXPECT_EQ(ComputeHoldLeft(true, 12), 12);
	EXPECT_EQ(ComputeHoldLeft(true, 0), 0);
	EXPECT_EQ(ComputeHoldLeft(true, kHeldUntilReleased), -1);
}

TEST(ActorHold, AFreshRunHasNoCountAndOwesNothing)
{
	const HoldRun run;
	EXPECT_EQ(run.left, kHeldUntilReleased);
	EXPECT_EQ(run.owes, 0u);
	EXPECT_EQ(run.state, nullptr);
}

TEST(ActorHold, AStateLastsWithTicsForeverOrAtRandom)
{
	EXPECT_TRUE(ComputeStateLasts(2, 0));
	EXPECT_TRUE(ComputeStateLasts(-1, 0));
	EXPECT_TRUE(ComputeStateLasts(0, 5));
	EXPECT_FALSE(ComputeStateLasts(0, 0));
}

TEST(ActorHold, NoPainRefusesOnlyPainLabels)
{
	EXPECT_TRUE(ComputePoseRefused("Pain", true));
	EXPECT_TRUE(ComputePoseRefused("pAIN.Fire", true));
	EXPECT_FALSE(ComputePoseRefused("Pain", false));
	EXPECT_FALSE(ComputePoseRefused("Painful", true));
	EXPECT_FALSE(ComputePoseRefused("Pai", true));
	EXPECT_FALSE(ComputePoseRefused("", true));
	EXPECT_FALSE(ComputePoseRefused("Death", true));
}

TEST(ActorHold, FrameLettersAreDecoratesOwn)
{
	EXPECT_EQ(ComputeFrameLetter(0), 'A');
	EXPECT_EQ(ComputeFrameLetter(7), 'H');
	EXPECT_EQ(ComputeFrameLetter(28), ']');
	EXPECT_EQ(ComputeFrameLetter(29), '#');
	EXPECT_EQ(ComputeFrameLetter(-1), '#');
}

TEST(ActorHold, APoseIsTheFirstFrameThatLasts)
{
	const Frame demon[] = { { Shows(kSarg, 7), 1 }, { Shows(kSarg, 7), 0 } };
	ExpectLook(PoseOf(demon), kSarg, 7);
	const Frame late[] = { { Shows(kEmpty, 0, false), 1 }, { Shows(kEmpty, 0), 2 }, { Shows(kSarg, 3, false), 3 }, { Shows(kMissing, 2), 4 }, { Shows(kSarg, 7), -1 } };
	ExpectLook(PoseOf(late), kSarg, 7);
}

TEST(ActorHold, APoseTakesKeptPartsFromTheActorAndSkipsAFrameThatKeepsBoth)
{
	const Frame keepsSprite[] = { { { { 2, 0 }, true, true, true }, 1 }, { { { 2, 7 }, true, false, true }, -1 } };
	ExpectLook(PoseOf(keepsSprite), kOwn.sprite, 7);
	const Frame keepsFrame[] = { { { { kSarg, 0 }, false, true, true }, -1 } };
	ExpectLook(PoseOf(keepsFrame), kSarg, kOwn.frame);
}

TEST(ActorHold, NoPoseFromNoStateAnEndOrALoopWithNoPicture)
{
	const Frame ends[] = { { Shows(kEmpty, 0), -1 } };
	ExpectLook(PoseOf(ends), -1, -1);
	const Frame loops[] = { { Shows(kEmpty, 0), 1 }, { Shows(kSarg, 0, false), 0 } };
	ExpectLook(PoseOf(loops), -1, -1);
	Look out = { 5, 5 };
	EXPECT_FALSE(ComputePoseLook((const Frame *)nullptr, kOwn, [](const Frame *f) { return f; }, [](const Frame *f) { return f->face; },
		[](const Look &) { return true; }, out));
	ExpectLook(out, 5, 5);
}

TEST(ActorHold, ReleasedInItsStateItShowsItsOwnPictureAgain)
{
	const Look pose = { kSarg, 7 };
	ExpectLook(ComputeReleasedLook(pose, pose, kOwn, true, false, false), kOwn.sprite, kOwn.frame);
	ExpectLook(ComputeReleasedLook({ kSarg, 8 }, pose, kOwn, true, false, false), kSarg, 8);
	ExpectLook(ComputeReleasedLook({ 3, 7 }, pose, kOwn, true, false, false), 3, 7);
}

TEST(ActorHold, ReleasedInAnotherStateOnlyKeptPartsLeaveThePose)
{
	const Look pose = { kSarg, 7 };
	ExpectLook(ComputeReleasedLook(pose, pose, kOwn, false, false, false), kSarg, 7);
	ExpectLook(ComputeReleasedLook(pose, pose, kOwn, false, true, false), kOwn.sprite, 7);
	ExpectLook(ComputeReleasedLook(pose, pose, kOwn, false, false, true), kSarg, kOwn.frame);
	ExpectLook(ComputeReleasedLook({ 3, 4 }, pose, kOwn, false, true, true), 3, 4);
}

TEST(ActorHold, AHeldMirrorStandsOnTheRecordsTics)
{
	EXPECT_EQ(ComputeMirrorHoldTics(5, 8), 5);
	EXPECT_EQ(ComputeMirrorHoldTics(0, 8), 1);
	EXPECT_EQ(ComputeMirrorHoldTics(255, -1), -1);
}

TEST(ActorHold, AClientOwesTheStateUntilToldSinceTheEdge)
{
	EXPECT_FALSE(ComputeHoldOwesState(0, 0));
	EXPECT_FALSE(ComputeHoldOwesState(0, 9));
	EXPECT_TRUE(ComputeHoldOwesState(9, 0));
	EXPECT_TRUE(ComputeHoldOwesState(9, 8));
	EXPECT_FALSE(ComputeHoldOwesState(9, 9));
	EXPECT_FALSE(ComputeHoldOwesState(9, 10));
	EXPECT_TRUE(ComputeHoldOwesState(3, 65530));
	EXPECT_FALSE(ComputeHoldOwesState(65530, 3));
}

TEST(ActorHold, AnEdgeIsItsFramesLowWordAndNeverNone)
{
	EXPECT_EQ(ComputeHoldEdge(7), 7);
	EXPECT_EQ(ComputeHoldEdge(0x10007), 7);
	EXPECT_EQ(ComputeHoldEdge(0x20000), 1);
}

TEST(ActorHold, AStatesAgeLeavesOutItsHeldTics)
{
	EXPECT_EQ(ComputeUnheldAge(73, 70, false), 3);
	EXPECT_EQ(ComputeUnheldAge(73, 70, true), 0);
	EXPECT_EQ(ComputeUnheldAge(4, 0, false), 4);
	EXPECT_EQ(ComputeUnheldAge(4, 5, false), 0);
}

TEST(ActorHold, AReleasedMirrorRunsUntilItLeavesTheRecordsStateWithTheServer)
{
	EXPECT_EQ(ComputeReleasedRun(105, 104), 1);
	EXPECT_EQ(ComputeReleasedRun(105, 98), 7);
	EXPECT_EQ(ComputeReleasedRun(105, 105), 0);
	EXPECT_EQ(ComputeReleasedRun(104, 105), -1);
	EXPECT_EQ(ComputeReleasedRun(-1, 105), -1);
	EXPECT_EQ(ComputeReleasedRun(105, -1), -1);
}
