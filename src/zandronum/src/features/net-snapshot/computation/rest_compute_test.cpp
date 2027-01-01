// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "rest_compute.h"
#include <gtest/gtest.h>
#include <cstring>

using namespace zx::netsnapshot;

// [Kaori-Chani] Only an idle visit starts a rest, and any one thing that could change a mirror
// without waking it keeps it up.
TEST(SnapshotRest, OnlyAnIdleVisitWithNothingLeftToDoStartsOne)
{
	SnapRestVisit v;
	memset(&v, 0, sizeof(v));
	EXPECT_FALSE(ComputeMayRest(v));
	v.bIdle = true;
	EXPECT_TRUE(ComputeMayRest(v));
	bool SnapRestVisit::* const keeps[] = { &SnapRestVisit::bMoves, &SnapRestVisit::bOwed,
		&SnapRestVisit::bDriven };
	for (bool SnapRestVisit::* keep : keeps)
	{
		v.*keep = true;
		EXPECT_FALSE(ComputeMayRest(v));
		v.*keep = false;
	}
}

// [Kaori-Chani] Mirrors that all fell asleep on one tic wake over 32 of them, none of those tics
// taking over twice its share, whether their ids run on or lie apart.
TEST(SnapshotRest, MirrorsAsleepTogetherWakeApart)
{
	for (unsigned int step : { 1u, 2u, 16u, 32u })
	{
		int woken[SNAP_REST_MOST + 1] = { 0 };
		for (unsigned int k = 0; k < 6400; ++k)
		{
			const int cap = ComputeRestCap(40 + k * step);
			ASSERT_GE(cap, SNAP_REST_LEAST);
			ASSERT_LE(cap, SNAP_REST_MOST);
			++woken[cap];
		}
		for (int tic = SNAP_REST_LEAST; tic <= SNAP_REST_MOST; ++tic)
		{
			EXPECT_GT(woken[tic], 100) << "tic " << tic << " step " << step;
			EXPECT_LT(woken[tic], 400) << "tic " << tic << " step " << step;
		}
	}
}

// [Kaori-Chani] A rest ends with its frame or at its cap, and one that would skip no visit isn't
// begun; a frame with no tics yet waits for a record.
TEST(SnapshotRest, ItEndsWithItsFrameOrAtItsCap)
{
	EXPECT_EQ(40, ComputeRestTics(-1, 40));
	EXPECT_EQ(40, ComputeRestTics(100, 40));
	EXPECT_EQ(6, ComputeRestTics(6, 40));
	EXPECT_EQ(2, ComputeRestTics(2, 40));
	EXPECT_EQ(0, ComputeRestTics(1, 40));
	EXPECT_EQ(0, ComputeRestTics(0, 40));
}

// [Kaori-Chani] The clock may move many tics at once, past the end as well as onto it.
TEST(SnapshotRest, AClockThatJumpsPastItsEndEndsIt)
{
	EXPECT_EQ(SNAP_REST_ON, ComputeRestStep(0, 6, 0));
	EXPECT_EQ(SNAP_REST_ON, ComputeRestStep(5, 6, 0));
	EXPECT_EQ(SNAP_REST_OVER, ComputeRestStep(6, 6, 0));
	EXPECT_EQ(SNAP_REST_OVER, ComputeRestStep(41, 6, 3));
	EXPECT_EQ(SNAP_REST_OVER, ComputeRestStep(-3, 6, 0));
	EXPECT_EQ(SNAP_REST_ON, ComputeRestStep(2, 6, 3));
	EXPECT_EQ(SNAP_REST_CHECK, ComputeRestStep(3, 6, 3));
	EXPECT_EQ(SNAP_REST_CHECK, ComputeRestStep(5, 6, 3));
}

// [Kaori-Chani] A frame of 6 tics that slept 5 has its last left, the tics slept in all giving
// what one visit a tic would, and an endless frame stays so.
TEST(SnapshotRest, TheTicsSleptComeOffTheFrameAndEndNone)
{
	EXPECT_EQ(1, ComputeRestPaid(6, 5));
	EXPECT_EQ(6, ComputeRestPaid(6, 0));
	EXPECT_EQ(1, ComputeRestPaid(6, 9));
	EXPECT_EQ(-1, ComputeRestPaid(-1, 50));
	EXPECT_EQ(0, ComputeRestPaid(0, 3));
}

// [Kaori-Chani] One rest in the share is checked, on any tic it skips and none seldom, and each of
// an id's rests has its own turn.
TEST(SnapshotRest, ACheckFallsOnAnyTicOfARest)
{
	EXPECT_EQ(0, ComputeRestCheckAt(5, 1, 40, 0));
	EXPECT_EQ(0, ComputeRestCheckAt(5, 1, 1, 1));
	int at[40] = { 0 }, checked = 0;
	for (unsigned int k = 0; k < 40000; ++k)
	{
		const int tic = ComputeRestCheckAt(100 + k % 400, k / 400, 40, 4);
		ASSERT_GE(tic, 0);
		ASSERT_LT(tic, 40);
		++at[tic];
		checked += (tic > 0) ? 1 : 0;
	}
	EXPECT_NEAR(10000, checked, 600);
	for (int tic = 1; tic < 40; ++tic)
		EXPECT_NEAR(256, at[tic], 100) << "tic " << tic;
}

// [Kaori-Chani] Each tier's edges with their hysteresis: near till past its outer edge, back only
// within the inner, and straight from one end to the other.
TEST(SnapshotRest, ATierChangesOnlyPastItsHysteresis)
{
	const SnapTierBands bands = { 100, 200, 1000, 2000 };
	EXPECT_EQ(0, ComputeViewTier(0, 200, bands));
	EXPECT_EQ(1, ComputeViewTier(0, 201, bands));
	EXPECT_EQ(2, ComputeViewTier(0, 2001, bands));
	EXPECT_EQ(1, ComputeViewTier(1, 100, bands));
	EXPECT_EQ(0, ComputeViewTier(1, 99, bands));
	EXPECT_EQ(1, ComputeViewTier(1, 2000, bands));
	EXPECT_EQ(2, ComputeViewTier(1, 2001, bands));
	EXPECT_EQ(2, ComputeViewTier(2, 1000, bands));
	EXPECT_EQ(1, ComputeViewTier(2, 999, bands));
	EXPECT_EQ(0, ComputeViewTier(2, 99, bands));
}

// [Kaori-Chani] A solid mirror stays so to the outer edge, another turns solid within the inner one
// where its class collides, and none does that may not.
TEST(SnapshotRest, AMirrorTurnsSolidWithinTheBand)
{
	EXPECT_TRUE(ComputeMirrorSolid(true, true, false, 100, 100, 150));
	EXPECT_FALSE(ComputeMirrorSolid(true, true, false, 101, 100, 150));
	EXPECT_FALSE(ComputeMirrorSolid(true, false, false, 50, 100, 150));
	EXPECT_TRUE(ComputeMirrorSolid(true, false, true, 150, 100, 150));
	EXPECT_FALSE(ComputeMirrorSolid(true, true, true, 151, 100, 150));
	EXPECT_FALSE(ComputeMirrorSolid(false, true, true, 10, 100, 150));
}

// [Kaori-Chani] Every field a visit writes counts in its part, and the parts read by name.
TEST(SnapshotRest, EachFieldAVisitWritesIsCompared)
{
	SnapRestPose a;
	memset(&a, 0, sizeof(a));
	EXPECT_EQ(0u, ComputeRestDiffers(a, a));
	SnapRestPose b = a;
	b.at[2] = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_PLACE, ComputeRestDiffers(a, b));
	b = a; b.start[0] = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_START, ComputeRestDiffers(a, b));
	b = a; b.vel[1] = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_VEL, ComputeRestDiffers(a, b));
	unsigned int SnapRestPose::* const turns[] = { &SnapRestPose::angle, &SnapRestPose::startAngle,
		&SnapRestPose::pitch };
	for (unsigned int SnapRestPose::* turn : turns)
	{
		b = a; b.*turn = 1;
		EXPECT_EQ((unsigned int)SNAP_REST_TURN, ComputeRestDiffers(a, b));
	}
	b = a; b.sprite = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_LOOK, ComputeRestDiffers(a, b));
	b = a; b.frame = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_LOOK, ComputeRestDiffers(a, b));
	b = a; b.alpha = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_LOOK, ComputeRestDiffers(a, b));
	b = a; b.effects = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_LOOK, ComputeRestDiffers(a, b));
	b = a; b.flags = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_FLAGS, ComputeRestDiffers(a, b));
	b = a; b.renderflags = 1;
	EXPECT_EQ((unsigned int)SNAP_REST_FLAGS, ComputeRestDiffers(a, b));
	b = a; b.state = &a;
	EXPECT_EQ((unsigned int)SNAP_REST_STATE, ComputeRestDiffers(a, b));
	b = a; b.tics = 1; b.clock = 1;
	EXPECT_EQ((unsigned int)(SNAP_REST_TICS | SNAP_REST_CLOCK), ComputeRestDiffers(a, b));

	char text[64];
	ComputeRestPartsText(0, text, sizeof(text));
	EXPECT_STREQ("", text);
	ComputeRestPartsText(SNAP_REST_PLACE | SNAP_REST_TICS | SNAP_REST_CLOCK, text, sizeof(text));
	EXPECT_STREQ("place tics clock", text);
	char tight[8];
	ComputeRestPartsText(511, tight, sizeof(tight));
	EXPECT_STREQ("place s", tight);
}

// [Kaori-Chani] A frame that makes up a stall's tics walks a body into mirrors that were out of the
// band as it began, so solidity is judged again each half of it; two tics' walk judges nothing.
TEST(SnapshotRest, SolidityIsJudgedAgainOnceTheBodyWentHalfTheBand)
{
	EXPECT_FALSE(ComputeSolidStale(0, 512));
	EXPECT_FALSE(ComputeSolidStale(34 * 34, 512)) << "two tics' run";
	EXPECT_FALSE(ComputeSolidStale(255 * 255, 512));
	EXPECT_TRUE(ComputeSolidStale(256 * 256, 512));
	EXPECT_TRUE(ComputeSolidStale(1000000000000LL, 512)) << "a teleport";
}
