// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: clock_compute_test.cpp
//
// Description: Tests for clock_compute: the model's date for a tic, which
// source dates a sample's ages, convergence through noise and recovery from a
// step, each way a sample re-seeds or is refused, and an event's age.
//
//-----------------------------------------------------------------------------

#include "clock_compute.h"
#include <gtest/gtest.h>

#include <math.h>
#include <string.h>
#include <vector>

using namespace zx::netsnapshot;

// [Kaori-Chani] Feeds `n` samples on the line baseMS + msPerTic * (tic - firstTic) and returns
// how many were not accepted.
static unsigned int clocktest_Feed(SnapClockModel& m, int firstTic, int n, double baseMS,
	double msPerTic)
{
	unsigned int notAccepted = 0;
	for (int i = 0; i < n; ++i)
	{
		const SnapClockSampled s = ComputeClockSample(m, firstTic + i,
			(unsigned int)(baseMS + i * msPerTic));
		if (s.outcome != SNAP_CLOCK_ACCEPTED)
			++notAccepted;
	}
	return notAccepted;
}

// [Kaori-Chani] The date for a tic, on the line 1000 + 5 + 28.5 per tic from tic 100.
TEST(SnapshotClock, TheModelDatesATicOnItsLine)
{
	static const struct { int tic; double want; } cases[] =
	{
		{ 100, 1005.0 },	// the base tic
		{ 110, 1290.0 },	// after it
		{ 90, 720.0 },		// before it
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_NEAR(cases[i].want, ComputeClockDate(1000, 5.0, 28.5, 100, cases[i].tic), 1e-9)
			<< "tic " << cases[i].tic;
	}
}

TEST(SnapshotClock, TheAgeSourceFollowsTrustAndJitter)
{
	static const struct { bool bTrusted; double jitter; int max; int want; } cases[] =
	{
		{ false, 3.0, 50, SNAP_AGE_UNTRUSTED },	// untrusted, whatever the jitter
		{ true, 3.0, 50, SNAP_AGE_MODEL },
		{ true, 50.0, 50, SNAP_AGE_MODEL },		// on the limit
		{ true, 50.5, 50, SNAP_AGE_JITTERY },
		{ true, 276.7, 0, SNAP_AGE_MODEL },		// 0: never falls back
		{ true, 276.7, -5, SNAP_AGE_MODEL },	// nor below it
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_EQ(cases[i].want, ComputeAgeSource(cases[i].bTrusted, cases[i].jitter, cases[i].max))
			<< "case " << i << ": jitter " << cases[i].jitter << ", max " << cases[i].max;
	}
}

TEST(SnapshotClock, AFreshModelIsNeitherReadyNorTrusted)
{
	SnapClockModel m;
	EXPECT_FALSE(ComputeClockReady(m));
	EXPECT_FALSE(ComputeClockTrusted(m));
	EXPECT_EQ(1000.0 / TICRATE, ComputeClockMsPerTic(m));
	EXPECT_TRUE(ComputeClockFeeds(m, -5));
}

// [Kaori-Chani] 30.0 ms/tic with deterministic jitter, then the clock jumps 10 s and the model
// must recover to the new regime.
TEST(SnapshotClock, TheModelConvergesThroughNoiseAndRecoversFromAStep)
{
	SnapClockModel m;
	for (int i = 0; i < 200; ++i)
		ComputeClockSample(m, 1000 + i, (unsigned int)(50000.0 + i * 30.0 + ((i * 7) % 7) - 3));
	EXPECT_TRUE(ComputeClockReady(m));
	EXPECT_NEAR(30.0, ComputeClockMsPerTic(m), 0.5);

	for (int i = 200; i < 500; ++i)
		ComputeClockSample(m, 1000 + i, (unsigned int)(60000.0 + i * 30.0));
	EXPECT_NEAR(30.0, ComputeClockMsPerTic(m), 0.5) << "after a ten-second step";
}

// [Kaori-Chani] Only a newer tic feeds, and a trusted fit maps a time back to its tic.
TEST(SnapshotClock, OnlyANewerTicFeedsAndATrustedFitMapsATimeBack)
{
	SnapClockModel m;
	for (int i = 0; i < 200; ++i)
		ComputeClockSample(m, 1000 + i, (unsigned int)(50000.0 + i * 30.0 + ((i * 7) % 7) - 3));
	for (int i = 200; i < 500; ++i)
		ComputeClockSample(m, 1000 + i, (unsigned int)(60000.0 + i * 30.0));

	EXPECT_FALSE(ComputeClockFeeds(m, 1499));
	EXPECT_TRUE(ComputeClockFeeds(m, 1500));

	double tic = 0.0;
	ASSERT_TRUE(ComputeClockTrusted(m));
	ASSERT_TRUE(ComputeClockTicAt(m, 60000 + 1400 * 30, tic));
	EXPECT_NEAR(2400.0, tic, 0.5);
}

TEST(SnapshotClock, AnUntrustedModelMapsNoTime)
{
	SnapClockModel fresh;
	double tic = 0.0;
	EXPECT_FALSE(ComputeClockTicAt(fresh, 1000, tic));
}

// [Kaori-Chani] A trusted fit maps a time back with its mean residual in tics; a ready one maps
// none, as a map load's burst may still be in its window.
TEST(SnapshotClock, ATrustedFitMapsATimeBackWithItsSpread)
{
	SnapClockModel m;
	double tic = 0.0, spread = -1.0;
	const int trust = CLENT_CLOCK_TRUST_SAMPLES;
	clocktest_Feed(m, 1000, trust - 1, 50000.0, 30.0);
	ASSERT_TRUE(ComputeClockReady(m));
	EXPECT_FALSE(ComputeClockFitTicAt(m, 50000, tic, spread)) << "ready, a sample short of trust";
	for (int i = trust - 1; i < trust + 7; ++i)
		ComputeClockSample(m, 1000 + i, (unsigned int)(50000.0 + i * 30.0 + ((i % 2) ? 6 : -6)));
	ASSERT_TRUE(ComputeClockFitTicAt(m, 50000 + 30 * 200, tic, spread));
	EXPECT_NEAR(1200.0, tic, 0.3);
	EXPECT_GT(spread, 0.0);
	EXPECT_NEAR(m.windowResid / m.slope, spread, 1e-9);
}

// [Kaori-Chani] Ready from CLENT_CLOCK_MIN_READY samples, trusted from CLENT_CLOCK_TRUST_SAMPLES.
TEST(SnapshotClock, ReadyAndTrustedArriveAtTheirSampleCounts)
{
	const int ready = CLENT_CLOCK_MIN_READY, trust = CLENT_CLOCK_TRUST_SAMPLES;
	SnapClockModel n;

	clocktest_Feed(n, 0, ready - 1, 0.0, 30.0);
	EXPECT_FALSE(ComputeClockReady(n)) << "one sample short of ready";
	clocktest_Feed(n, ready - 1, 1, 30.0 * (ready - 1), 30.0);
	EXPECT_TRUE(ComputeClockReady(n));

	clocktest_Feed(n, ready, trust - ready - 1, 30.0 * ready, 30.0);
	EXPECT_FALSE(ComputeClockTrusted(n)) << "one sample short of trusted";
	clocktest_Feed(n, trust - 1, 1, 30.0 * (trust - 1), 30.0);
	EXPECT_TRUE(ComputeClockTrusted(n));
}

// [Kaori-Chani] Under two samples, or every sample on one tic, there is no line.
TEST(SnapshotClock, NoLineUnderTwoSamplesOrOnASingleTic)
{
	SnapClockModel m;
	ComputeClockRefit(m);
	EXPECT_FALSE(m.fitValid);

	EXPECT_EQ(SNAP_CLOCK_ACCEPTED, ComputeClockSample(m, 10, 1000).outcome);
	EXPECT_EQ(SNAP_CLOCK_ACCEPTED, ComputeClockSample(m, 10, 1030).outcome);
	EXPECT_EQ(2u, m.count);
	EXPECT_FALSE(m.fitValid);
}

// [Kaori-Chani] A tic going back, arrival going back, or a gap past the step re-seeds on that
// sample; a gap of exactly the step does not.
TEST(SnapshotClock, AnOutOfOrderOrSteppedSampleReseeds)
{
	SnapClockModel m;
	ComputeClockSample(m, 10, 1000);
	ComputeClockSample(m, 10, 1030);

	EXPECT_EQ(SNAP_CLOCK_RESET, ComputeClockSample(m, 9, 1100).outcome) << "a tic going back";
	EXPECT_EQ(0u, m.count);
	EXPECT_EQ(9, m.baseTic);
	EXPECT_EQ(1100u, m.baseMS);
	EXPECT_TRUE(m.haveLast);

	EXPECT_EQ(SNAP_CLOCK_RESET, ComputeClockSample(m, 20, 1000).outcome) << "arrival going back";
	EXPECT_EQ(20, m.baseTic);
	EXPECT_EQ(1000u, m.baseMS);

	EXPECT_EQ(SNAP_CLOCK_ACCEPTED,
		ComputeClockSample(m, 21, 1000 + CLENT_CLOCK_STEP_MS).outcome) << "exactly the step";
	EXPECT_EQ(SNAP_CLOCK_RESET,
		ComputeClockSample(m, 22, 1001 + 2 * CLENT_CLOCK_STEP_MS).outcome) << "past the step";
}

// [Kaori-Chani] On a steady line the floor decides: 2.5 s off is rejected, and a run of
// rejections re-seeds on the last.
TEST(SnapshotClock, ARunOfFarSamplesReseedsOnTheLast)
{
	SnapClockModel r;
	ASSERT_EQ(0u, clocktest_Feed(r, 100, 20, 10000.0, 30.0));
	ASSERT_TRUE(r.fitValid);

	unsigned int rejected = 0;
	int reseededAt = -1;
	for (int i = 0; (i < CLENT_CLOCK_MAX_SKIP_RUN) && (reseededAt < 0); ++i)
	{
		const SnapClockSampled s = ComputeClockSample(r, 120 + i,
			(unsigned int)(10000.0 + (20 + i) * 30.0 + 2500.0));
		if (s.outcome == SNAP_CLOCK_REJECTED)
			++rejected;
		else if (s.outcome == SNAP_CLOCK_RESEEDED)
			reseededAt = i;
	}
	EXPECT_EQ((unsigned int)(CLENT_CLOCK_MAX_SKIP_RUN - 1), rejected);
	EXPECT_EQ(CLENT_CLOCK_MAX_SKIP_RUN - 1, reseededAt);
	EXPECT_EQ(0u, r.count);
	EXPECT_EQ(0u, r.accepted);
	EXPECT_EQ(120 + CLENT_CLOCK_MAX_SKIP_RUN - 1, r.baseTic);
	EXPECT_TRUE(r.haveBase);
}

// [Kaori-Chani] A small residual is accepted and reported, and clears the skip run.
TEST(SnapshotClock, ANearSampleIsAcceptedWithItsResidual)
{
	SnapClockModel q;
	clocktest_Feed(q, 100, 20, 10000.0, 30.0);

	const SnapClockSampled sampled = ComputeClockSample(q, 120, 10000 + 20 * 30 + 40);
	EXPECT_EQ(SNAP_CLOCK_ACCEPTED, sampled.outcome);
	EXPECT_TRUE(sampled.bResidual);
	EXPECT_NEAR(40.0, sampled.residual, 5.0);
	EXPECT_EQ(0u, q.skipRun);
	EXPECT_EQ(21u, q.count);
}

// [Kaori-Chani] Past the floor's reach the spread decides: a stream jittering by 600 ms accepts
// 2.5 s off, which the floor alone would reject.
TEST(SnapshotClock, AWideSpreadAcceptsWhatTheFloorAloneWouldReject)
{
	SnapClockModel j;
	for (int i = 0; i < 60; ++i)
		ComputeClockSample(j, 1000 + 50 * i, (unsigned int)(100000.0 + i * 1500.0
			+ ((i & 1) ? 600.0 : -600.0)));
	ASSERT_GT(8.0 * j.meanAbsResid, CLENT_CLOCK_OUTLIER_FLOOR_MS) << "the spread must pass the floor";

	const SnapClockSampled sampled = ComputeClockSample(j, 1000 + 50 * 60,
		(unsigned int)(100000.0 + 60 * 1500.0 + 2500.0));
	EXPECT_EQ(SNAP_CLOCK_ACCEPTED, sampled.outcome);
	EXPECT_TRUE(sampled.bResidual);
	EXPECT_GT(sampled.residual, CLENT_CLOCK_OUTLIER_FLOOR_MS);
}

// [Kaori-Chani] A frame number counts pumps, not tics, so frame 400 can be game tic 1000; an event
// at 992 is 8 tics old only on the game clock.
TEST(SnapshotEventAge, CountsOnTheGameClock)
{
	const int newestGameTic = 1000;
	EXPECT_EQ(8, ComputeEventAge(newestGameTic, 992));
	EXPECT_EQ(3u, ComputeEventAgeBucket(ComputeEventAge(newestGameTic, 992)));
}

// [Kaori-Chani] An event dated before its occupancy's enter is refused, one at or after it taken.
TEST(SnapshotEventOccupant, AnEventBeforeTheOccupancysEnterIsAPreviousOccupants)
{
	EXPECT_TRUE(ComputeEventBeforeOccupant(11, 12));
	EXPECT_FALSE(ComputeEventBeforeOccupant(12, 12));
	EXPECT_FALSE(ComputeEventBeforeOccupant(13, 12));
	EXPECT_TRUE(ComputeEventBeforeOccupant(-1, 0));
}

// [Kaori-Chani] The tics compare by signed difference, so an occupancy near the int's wrap holds.
TEST(SnapshotEventOccupant, HoldsAcrossTheIntsWrap)
{
	EXPECT_TRUE(ComputeEventBeforeOccupant(2147483647, -2147483647 - 1 + 2));
	EXPECT_FALSE(ComputeEventBeforeOccupant(-2147483647 - 1 + 2, 2147483647));
}

// [Kaori-Chani] The event's tic is a WORD, so the difference holds across its wrap.
TEST(SnapshotEventAge, HoldsAcrossTheWordWrap)
{
	EXPECT_EQ(2, ComputeEventAge(65536 + 1, 65535));
	EXPECT_EQ(-3, ComputeEventAge(65536 + 1, 4));
}

TEST(SnapshotEventAge, BucketsAtTheReportsEdges)
{
	EXPECT_EQ(0u, ComputeEventAgeBucket(-5));
	EXPECT_EQ(0u, ComputeEventAgeBucket(1));
	EXPECT_EQ(1u, ComputeEventAgeBucket(2));
	EXPECT_EQ(1u, ComputeEventAgeBucket(3));
	EXPECT_EQ(2u, ComputeEventAgeBucket(4));
	EXPECT_EQ(2u, ComputeEventAgeBucket(6));
	EXPECT_EQ(3u, ComputeEventAgeBucket(7));
	EXPECT_EQ(3u, ComputeEventAgeBucket(11));
	EXPECT_EQ(4u, ComputeEventAgeBucket(12));
}

// [Kaori-Chani] A datagram's mark: "f" its frame's first, "l" its last, "fl" the only one.
static SnapDatagramMark Mark(unsigned int seq, const char* place = "fl")
{
	SnapDatagramMark mark = { seq, strchr(place, 'f') != NULL, strchr(place, 'l') != NULL };
	return mark;
}

// [Kaori-Chani] The tics of [from, to] not told whole.
static std::vector<int> Doubt(const SnapHeard& heard, int from, int to)
{
	std::vector<int> tics;
	for (int tic = from; tic <= to; ++tic)
	{
		if (ComputeHeardWhole(heard, tic) == false)
			tics.push_back(tic);
	}
	return tics;
}

typedef std::vector<int> Tics;

// [Kaori-Chani] Frames of one datagram: a lost one's tic alone is in doubt, till it comes late, and
// a tic the server sent nothing for isn't.
TEST(SnapshotHeard, OnlyALostFramesTicsAreInDoubt)
{
	SnapHeard heard;
	ComputeHeardStart(heard, Mark(10), 100);
	EXPECT_EQ(Tics({ 98, 99 }), Doubt(heard, 98, 101)) << "before the stream, and not due yet";
	ComputeHeardTake(heard, Mark(11), 101);
	ComputeHeardTake(heard, Mark(12), 103);
	EXPECT_EQ(Tics(), Doubt(heard, 100, 104)) << "no number skipped, so 102 had no frame";
	ComputeHeardTake(heard, Mark(15), 106);
	EXPECT_EQ(Tics({ 104, 105 }), Doubt(heard, 100, 107));
	ComputeHeardTake(heard, Mark(14), 105);
	EXPECT_EQ(Tics({ 104 }), Doubt(heard, 100, 107)) << "late";
	ComputeHeardTake(heard, Mark(14), 105);
	EXPECT_EQ(Tics({ 104 }), Doubt(heard, 100, 107)) << "twice";
	ComputeHeardTake(heard, Mark(17), 108);
	ComputeHeardTake(heard, Mark(13), 104);
	EXPECT_EQ(Tics({ 107 }), Doubt(heard, 100, 108)) << "an older gap closed, not the newer";
	EXPECT_EQ(2u, heard.gapCount) << "with what went before the stream";
	EXPECT_EQ(108, ComputeHeardEnd(heard));
}

// [Kaori-Chani] A cut frame is told whole only once all of it came, whichever part is lost.
TEST(SnapshotHeard, ACutFrameIsInDoubtWithoutAnyOfItsDatagrams)
{
	for (int lost = 0; lost < 3; ++lost)
	{
		static const char* const place[3] = { "f", "", "l" };
		SnapHeard heard;
		ComputeHeardStart(heard, Mark(1), 50);
		for (int k = 0; k < 3; ++k)
		{
			if (k != lost)
				ComputeHeardTake(heard, Mark(2 + k, place[k]), 51);
			if (k < 2)
			{
				EXPECT_FALSE(ComputeHeardWhole(heard, 51) && (heard.tic == 51)) << lost << k;
			}
		}
		EXPECT_EQ((lost == 2) ? 50 : 51, ComputeHeardEnd(heard)) << "more may be on its way";
		ComputeHeardTake(heard, Mark(5), 52);
		EXPECT_EQ(Tics({ 51 }), Doubt(heard, 50, 52)) << lost;
		EXPECT_EQ(52, ComputeHeardEnd(heard));
		ComputeHeardTake(heard, Mark(2 + lost, place[lost]), 51);
		EXPECT_EQ(Tics(), Doubt(heard, 50, 52)) << lost;
	}
}

// [Kaori-Chani] A gap over the ends of two cut frames leaves both in doubt, each settled by its
// own.
TEST(SnapshotHeard, AGapAcrossTwoFramesIsSettledByEach)
{
	SnapHeard heard;
	ComputeHeardStart(heard, Mark(1, "f"), 50);
	EXPECT_EQ(Tics({ 50 }), Doubt(heard, 50, 51));
	EXPECT_EQ(49, ComputeHeardEnd(heard));
	ComputeHeardTake(heard, Mark(5, "l"), 52);
	EXPECT_EQ(Tics({ 50, 51, 52 }), Doubt(heard, 50, 52));
	ComputeHeardTake(heard, Mark(2, "l"), 50);
	EXPECT_EQ(Tics({ 51, 52 }), Doubt(heard, 50, 52));
	ComputeHeardTake(heard, Mark(4, "f"), 52);
	EXPECT_EQ(Tics({ 51 }), Doubt(heard, 50, 52));
	ComputeHeardTake(heard, Mark(3), 51);
	EXPECT_EQ(Tics(), Doubt(heard, 50, 52));
}

// [Kaori-Chani] A first datagram that isn't its frame's first leaves that frame in doubt, and one
// missing with no tic between its neighbours leaves both theirs.
TEST(SnapshotHeard, WhatCannotBePlacedStaysInDoubt)
{
	SnapHeard heard;
	ComputeHeardStart(heard, Mark(7, "l"), 50);
	EXPECT_EQ(Tics({ 49, 50 }), Doubt(heard, 49, 50));
	ComputeHeardTake(heard, Mark(6, "f"), 50);
	EXPECT_EQ(Tics({ 49 }), Doubt(heard, 49, 50));
	ComputeHeardTake(heard, Mark(9), 51);
	EXPECT_EQ(Tics({ 49, 50, 51 }), Doubt(heard, 49, 51));
}

// [Kaori-Chani] A recording's payload has no number, so nothing is known missing.
TEST(SnapshotHeard, APayloadWithNoNumberIsAWholeFrame)
{
	SnapHeard heard;
	ComputeHeardStart(heard, SnapDatagramMark(), 50);
	EXPECT_EQ(Tics({ 49 }), Doubt(heard, 49, 50));
	ComputeHeardTake(heard, SnapDatagramMark(), 53);
	ComputeHeardTake(heard, SnapDatagramMark(), 52);
	EXPECT_EQ(Tics(), Doubt(heard, 50, 53));
	EXPECT_EQ(53, ComputeHeardEnd(heard));
}

// [Kaori-Chani] 64 tics are told of and as many gaps kept, two taken for one past them, which
// leaves no lost tic told.
TEST(SnapshotHeard, KeepsSixtyFourTicsAndGaps)
{
	SnapHeard heard;
	ComputeHeardStart(heard, Mark(1), 0);
	ComputeHeardTake(heard, Mark(3), 2);
	ComputeHeardTake(heard, Mark(4), 64);
	EXPECT_FALSE(ComputeHeardWhole(heard, 1)) << "the oldest kept";
	ComputeHeardTake(heard, Mark(5), 65);
	EXPECT_TRUE(ComputeHeardWhole(heard, 1)) << "too old to say";
	ComputeHeardTake(heard, Mark(6), 67);
	EXPECT_EQ(0u, heard.gapCount) << "and its gap is dropped";

	// [Kaori-Chani] Cut frames of four with every other datagram lost: two gaps a tic.
	ComputeHeardStart(heard, Mark(1), 100);
	for (int tic = 101; tic < 150; ++tic)
	{
		const unsigned int seq = 2 + ((tic - 101) * 4);
		ComputeHeardTake(heard, Mark(seq + 1, ""), tic);
		ComputeHeardTake(heard, Mark(seq + 3, "l"), tic);
	}
	EXPECT_EQ(kSnapHeardGaps, heard.gapCount);
	EXPECT_EQ(49u, Doubt(heard, 101, 149).size());
	// [Kaori-Chani] A late one splits a gap of a full list, whose tics stay in doubt.
	const unsigned int seq = 2 + (48 * 4);
	ComputeHeardTake(heard, Mark(seq + 9, ""), 151);
	ComputeHeardTake(heard, Mark(seq + 6, ""), 150);
	EXPECT_EQ(kSnapHeardGaps, heard.gapCount);
	EXPECT_EQ(51u, Doubt(heard, 101, 151).size());
}

// [Kaori-Chani] A stream whole but for a cut of 30 tics: a loss in it is settled so long after the
// first tic past the cut, and one before it as ever.
TEST(SnapshotClock, ALossIsSettledFromTheFirstTicHeardAfterIt)
{
	SnapHeard heard;
	const SnapDatagramMark first = { 1, true, true };
	ComputeHeardStart(heard, first, 1);
	for (int tic = 2; tic <= 60; ++tic)
	{
		if ((tic >= 21) && (tic <= 50))
			continue;
		const SnapDatagramMark mark = { (unsigned int)tic, true, true };
		ComputeHeardTake(heard, mark, tic);
	}
	EXPECT_EQ(11, ComputeHeardSettled(heard, 20, 8));
	EXPECT_EQ(19, ComputeHeardSettled(heard, 51, 8)) << "the cut's own wait from tic 51 on";
	EXPECT_EQ(19, ComputeHeardSettled(heard, 58, 8));
	EXPECT_EQ(50, ComputeHeardSettled(heard, 59, 8));
	EXPECT_EQ(51, ComputeHeardSettled(heard, 60, 8));
}
