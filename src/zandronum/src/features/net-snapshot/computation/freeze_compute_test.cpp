// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: freeze_compute_test.cpp
//
// Description: Tests for the freeze history: what it holds, what a record
// tells, and the walks, state ends and ages that leave frozen tics out.
//
//-----------------------------------------------------------------------------

#include "freeze_compute.h"
#include "anim_compute.h"
#include <gtest/gtest.h>
#include <random>
#include <string>
#include <vector>

using namespace zx::netsnapshot;

namespace {

// [Kaori-Chani] A history noted from `first`, '#' a frozen tic and '.' one that ran.
SnapFreezeHist freezetest_Of(int first, const char* tics)
{
	SnapFreezeHist h;
	ComputeFreezeReset(h);
	for (int k = 0; tics[k] != '\0'; ++k)
		ComputeFreezeNote(h, first + k, tics[k] == '#');
	return h;
}

std::string freezetest_Read(const SnapFreezeHist& h, int from, int to)
{
	std::string out;
	for (int t = from; t <= to; ++t)
		out += ComputeFreezeFrozen(h, t) ? '#' : '.';
	return out;
}

// [Kaori-Chani] `walked` carried on to `to` against what is told, `debt` its own.
std::string freezetest_WalkOn(const SnapFreezeHist& told, SnapFreezeHist& walked,
	SnapFreezeDebt& debt, int to)
{
	const int first = walked.last + 1;
	for (int t = first; t <= to; ++t)
		ComputeFreezeNote(walked, t, ComputeFreezeWalk(told, walked, t, debt));
	return freezetest_Read(walked, first, to);
}

} // namespace

TEST(SnapshotFreeze, AnEmptyHistoryIsNeverFrozen)
{
	SnapFreezeHist h;
	ComputeFreezeReset(h);
	EXPECT_FALSE(ComputeFreezeFrozen(h, 5));
	EXPECT_EQ(0, ComputeFreezeCount(h, 0, 100));
	EXPECT_EQ(0u, ComputeFreezeMask(h, 50));
}

// [Kaori-Chani] A tic past the last is as it was, one before the first isn't frozen, and each
// count is of the tics past `from`.
TEST(SnapshotFreeze, ATicReadsAsNotedAndLaterOnesAsTheLast)
{
	const SnapFreezeHist h = freezetest_Of(100, "..##.#");
	EXPECT_EQ("....##.####", freezetest_Read(h, 98, 108));
	EXPECT_EQ(3, ComputeFreezeCount(h, 99, 105));
	EXPECT_EQ(2, ComputeFreezeCount(h, 102, 105));
	EXPECT_EQ(3, ComputeFreezeCount(h, 0, 105)) << "none before the first";
	EXPECT_EQ(5, ComputeFreezeCount(h, 102, 108)) << "the guessed tics count";
	EXPECT_EQ(4, ComputeFreezeCount(h, 106, 110)) << "a span past the last is all guessed";
	EXPECT_EQ(0, ComputeFreezeCount(h, 50, 60)) << "a span before the first";
	EXPECT_EQ(0, ComputeFreezeCount(h, 105, 105));
	EXPECT_EQ(0, ComputeFreezeCount(freezetest_Of(100, "##."), 102, 110)) << "thawed at the last";
}

TEST(SnapshotFreeze, ANoteFillsAGapAndKeepsATicAlreadyNoted)
{
	SnapFreezeHist h = freezetest_Of(10, ".#");
	ComputeFreezeNote(h, 14, false);
	EXPECT_EQ(".###.", freezetest_Read(h, 10, 14));
	ComputeFreezeNote(h, 12, false);
	EXPECT_EQ(".###.", freezetest_Read(h, 10, 14));
	ComputeFreezeNote(h, 14 + SNAP_FREEZE_TICS, true);
	EXPECT_EQ(14 + SNAP_FREEZE_TICS, h.first) << "a whole history on starts over";
	ComputeFreezeNote(h, 3, true);
	EXPECT_EQ(3, h.first) << "and so does one a whole history back";
	EXPECT_TRUE(ComputeFreezeFrozen(h, 3));
}

TEST(SnapshotFreeze, AFullHistoryDropsItsOldestTic)
{
	SnapFreezeHist h;
	ComputeFreezeReset(h);
	for (int t = 0; t < 3 * SNAP_FREEZE_TICS; ++t)
		ComputeFreezeNote(h, t, (t % 3) == 0);
	EXPECT_EQ(SNAP_FREEZE_TICS - 2, h.last - h.first);
	for (int t = h.first; t <= h.last; ++t)
		ASSERT_EQ((t % 3) == 0, ComputeFreezeFrozen(h, t)) << t;
	EXPECT_FALSE(ComputeFreezeFrozen(h, h.first - 1));
	EXPECT_EQ(10, ComputeFreezeCount(h, h.last - 30, h.last));
}

// [Kaori-Chani] The first record of a client, one after a gap, one lost behind a newer, and a
// copy: each leaves the server's own tics.
TEST(SnapshotFreeze, RecordsRebuildTheServersHistoryInAnyOrder)
{
	SnapFreezeHist server, client;
	ComputeFreezeReset(server);
	ComputeFreezeReset(client);
	for (int t = 200; t < 300; ++t)
		ComputeFreezeNote(server, t, (t >= 220) && ((t < 250) || (((t / 2) % 2) == 0)));
	ComputeFreezeTake(client, 225, ComputeFreezeMask(server, 225));
	EXPECT_EQ(freezetest_Read(server, 200, 225), freezetest_Read(client, 200, 225));
	EXPECT_TRUE(ComputeFreezeFrozen(client, 240)) << "a later tic is guessed as the last told";
	ComputeFreezeTake(client, 290, ComputeFreezeMask(server, 290));
	EXPECT_TRUE(ComputeFreezeFrozen(client, 251)) << "between two records' bits, still a guess";
	ComputeFreezeTake(client, 262, ComputeFreezeMask(server, 262));
	EXPECT_EQ(freezetest_Read(server, 200, 290), freezetest_Read(client, 200, 290));
	EXPECT_EQ(ComputeFreezeCount(server, 210, 290), ComputeFreezeCount(client, 210, 290));
	ComputeFreezeTake(client, 262, ComputeFreezeMask(server, 262));
	ComputeFreezeTake(client, 296, ComputeFreezeMask(server, 296));
	EXPECT_EQ(freezetest_Read(server, 200, 296), freezetest_Read(client, 200, 296));
	EXPECT_EQ(ComputeFreezeCount(server, 210, 296), ComputeFreezeCount(client, 210, 296));
}

TEST(SnapshotFreeze, ARecordBeforeAllHeldChangesNothingAndOneFarOnStartsOver)
{
	SnapFreezeHist h = freezetest_Of(500, "#.#");
	ComputeFreezeTake(h, 490, 0xFFFFFFFFu);
	EXPECT_EQ("..#.#", freezetest_Read(h, 498, 502));
	ComputeFreezeTake(h, 5000, 1u);
	EXPECT_EQ(".#", freezetest_Read(h, 4999, 5000));
	EXPECT_EQ(5000 - (SNAP_FREEZE_BITS - 1), h.first);
}

TEST(SnapshotFreeze, ARecordGoesOnlyWhereTheClientsGuessIsWrong)
{
	const SnapFreezeHist h = freezetest_Of(100, "..##..");
	EXPECT_FALSE(ComputeFreezeSends(h, 100, false, 101));
	EXPECT_TRUE(ComputeFreezeSends(h, 101, false, 102)) << "the freeze's first tic";
	EXPECT_FALSE(ComputeFreezeSends(h, 102, true, 103)) << "still frozen as told";
	EXPECT_TRUE(ComputeFreezeSends(h, 103, true, 104)) << "the thaw's";
	EXPECT_TRUE(ComputeFreezeSends(h, 101, false, 105)) << "a freeze that came and went unheard";
	EXPECT_FALSE(ComputeFreezeSends(h, 105, true, 105)) << "nothing since";
}

// [Kaori-Chani] Mirrors two tics ahead of what they are told walk two tics of the freeze, and pay
// both back once it thaws, so they end where a mirror told in time does.
TEST(SnapshotFreeze, AWalkAheadOfTheServerPaysItsWrongGuessesBack)
{
	const char* const tics = "......########......##....##..........";
	SnapFreezeHist server, told, walked;
	ComputeFreezeReset(server);
	ComputeFreezeReset(told);
	ComputeFreezeReset(walked);
	const int first = 1000, ahead = 2;
	int end = first;
	SnapFreezeDebt debt = { 0, 0 };
	for (int k = 0; tics[k] != '\0'; ++k, end = first + k)
	{
		ComputeFreezeNote(server, first + k, tics[k] == '#');
		ComputeFreezeTake(told, first + k, ComputeFreezeMask(server, first + k));
		const int clock = first + k + ahead;
		ComputeFreezeNote(walked, clock, ComputeFreezeWalk(told, walked, clock, debt));
	}
	EXPECT_TRUE(ComputeFreezeFrozen(server, first + 6));
	EXPECT_FALSE(ComputeFreezeFrozen(walked, first + 6)) << "walked before it was told";
	EXPECT_EQ(ComputeFreezeCount(server, first + 1, end - 1),
		ComputeFreezeCount(walked, first + 1, end - 1));
}

// [Kaori-Chani] A freeze that came and went between two records is owed whole, a tic at a time.
TEST(SnapshotFreeze, AFreezeToldAfterItEndedIsStillOwed)
{
	SnapFreezeHist walked = freezetest_Of(10, "......");
	const SnapFreezeHist told = freezetest_Of(10, "..##..");
	SnapFreezeDebt debt = { 9, 0 };
	EXPECT_EQ("##..", freezetest_WalkOn(told, walked, debt, 19));
	SnapFreezeHist over = freezetest_Of(10, "#####");
	debt = { 9, 0 };
	EXPECT_EQ(".#", freezetest_WalkOn(freezetest_Of(10, ".#####"), over, debt, 16))
		<< "one skipped too many is walked";
	SnapFreezeHist none;
	ComputeFreezeReset(none);
	debt.owed = 3;
	EXPECT_TRUE(ComputeFreezeWalk(told, none, 12, debt));
	EXPECT_EQ(11, debt.from);
	EXPECT_EQ(0, debt.owed) << "a walk begun owes nothing";
}

// [Kaori-Chani] Tic 12 was guessed frozen and paid for at 15: with 12 past the horizon and 15 not,
// the payment alone would count, and skip a tic the server thawed for.
TEST(SnapshotFreeze, AGuessAndItsPaymentAreForgottenTogether)
{
	const SnapFreezeHist told = freezetest_Of(10, "##...#......");
	SnapFreezeHist walked = freezetest_Of(10, "###.........");
	SnapFreezeDebt debt = { 9, 0 };
	EXPECT_EQ(std::string(300, '.'), freezetest_WalkOn(told, walked, debt, 321));
	// [Kaori-Chani] Five skipped too many and two of them paid back: three are forgotten, whole.
	const SnapFreezeHist told2 = freezetest_Of(10, ".....##.....");
	SnapFreezeHist walked2 = freezetest_Of(10, "#####.......");
	debt = { 9, 0 };
	EXPECT_EQ(std::string(300, '.'), freezetest_WalkOn(told2, walked2, debt, 321));
}

TEST(SnapshotFreeze, ASkipLongUnpaidIsForgottenAndALaterOneIsNot)
{
	// [Kaori-Chani] One skipped too many at 10, and none told frozen to pay it back with.
	SnapFreezeHist told = freezetest_Of(10, ".."), walked = freezetest_Of(10, "#.");
	SnapFreezeDebt debt = { 9, 0 };
	freezetest_WalkOn(told, walked, debt, 9 + SNAP_FREEZE_OWED);
	SnapFreezeHist soon = told, soonWalked = walked;
	SnapFreezeDebt soonDebt = debt;
	ComputeFreezeNote(soon, soonWalked.last + 1, true);
	EXPECT_EQ(".#", freezetest_WalkOn(soon, soonWalked, soonDebt, soonWalked.last + 2));
	freezetest_WalkOn(told, walked, debt, walked.last + 1);
	ComputeFreezeNote(told, walked.last + 1, true);
	EXPECT_EQ("##", freezetest_WalkOn(told, walked, debt, walked.last + 2)) << "forgotten";
	// [Kaori-Chani] An old skip unpaid and one newer: only the old goes.
	const SnapFreezeHist two = freezetest_Of(10, std::string(100, '.').c_str());
	SnapFreezeHist both = freezetest_Of(10, ("#" + std::string(60, '.') + "##.....").c_str());
	debt = { 9, 0 };
	EXPECT_FALSE(ComputeFreezeWalk(two, both, both.last + 1, debt));
	EXPECT_EQ(-2, debt.owed - ComputeFreezeCount(both, debt.from, both.last));
}

// [Kaori-Chani] Mirrors `lead` tics ahead as a freeze starts and told of its thaw in time: however
// long it lasts, past a whole history too, they come out of it where the server is.
TEST(SnapshotFreeze, ATicRunIntoAFreezeIsOwedTillTheThawHoweverLong)
{
	static const int FIRST = 1000, BEFORE = 20, AFTER = 20;
	const int lengths[] = { 10, SNAP_FREEZE_OWED, 200, 420, 3 * SNAP_FREEZE_TICS };
	for (int lead = 1; lead <= 6; ++lead)
	{
		for (int length : lengths)
		{
			SnapFreezeHist told, walked;
			ComputeFreezeReset(told);
			ComputeFreezeReset(walked);
			SnapFreezeDebt debt = { 0, 0 };
			int skipped = 0, clock = FIRST - 1;
			for (int k = 0; k < BEFORE + length + AFTER; ++k)
			{
				const int now = FIRST + k;
				ComputeFreezeNote(told, now, (k >= BEFORE) && (k < BEFORE + length));
				// [Kaori-Chani] Ahead up to the freeze's middle, and no more by its end.
				for (const int to = now + ((k < BEFORE + length / 2) ? lead : 0); clock < to;)
				{
					const bool bSkip = ComputeFreezeWalk(told, walked, ++clock, debt);
					ComputeFreezeNote(walked, clock, bSkip);
					skipped += bSkip ? 1 : 0;
				}
			}
			EXPECT_EQ(length, skipped) << "lead " << lead << " length " << length;
		}
	}
}

// [Kaori-Chani] Mirrors a few tics ahead at a freeze's start and its blinks, each with a frame that
// ends on a tic of its own, once told of it: none ends before the server's, nor over a lead and the
// tic a frame on its last can't give back after.
TEST(SnapshotFreeze, AFrameNeverEndsOnATicTheServerHeld)
{
	static const int FIRST = 1000;
	const std::string tics = "...................##########....######..####....##.................";
	const int count = (int)tics.size();
	for (int lead = 1; lead <= 4; ++lead)
	{
		for (int left = 5; left <= 45; ++left)
		{
			SnapFreezeHist told, walked;
			ComputeFreezeReset(told);
			ComputeFreezeReset(walked);
			int server = left, mirror = left, ended = -1, mirrorEnded = -1;
			int clock = FIRST - 1, stepped = FIRST - 1;
			for (int k = 0; (k < count) && ((ended < 0) || (mirrorEnded < 0)); ++k)
			{
				const int now = FIRST + k;
				ComputeFreezeNote(told, now, tics[k] == '#');
				if ((tics[k] != '#') && (--server == 0))
					ended = now;
				const int from = ComputeFreezeDiffers(told, walked);
				if (walked.bHave && (from < walked.last))
				{
					mirror = ComputeFreezeMended(mirror,
						ComputeFreezeOwed(told, walked, from, stepped));
					ComputeFreezeRetake(walked, told, from);
				}
				while (clock < now + lead)
				{
					++clock;
					ComputeFreezeNote(walked, clock, ComputeFreezeFrozen(told, clock));
				}
				while ((mirrorEnded < 0) && (stepped < ((mirror == 1) ? now : clock)))
				{
					++stepped;
					if ((ComputeFreezeStep(walked, told, stepped) == false) && (--mirror == 0))
						mirrorEnded = stepped;
				}
			}
			ASSERT_GE(ended, FIRST);
			EXPECT_GE(mirrorEnded, ended) << "lead " << lead << " left " << left;
			EXPECT_LE(mirrorEnded - ended - ComputeFreezeCount(told, ended, mirrorEnded),
				lead + 1) << "lead " << lead << " left " << left;
		}
	}
}

// [Kaori-Chani] From the first tic taken otherwise, none from before either history or too old, and
// a frame put right by no more than it has.
TEST(SnapshotFreeze, AWalkIsRetakenFromItsFirstWrongTic)
{
	const SnapFreezeHist told = freezetest_Of(10, "..###...");
	SnapFreezeHist walked = freezetest_Of(10, "....###.");
	EXPECT_EQ(11, ComputeFreezeDiffers(told, walked));
	EXPECT_EQ(2, ComputeFreezeOwed(told, walked, 11, 14));
	EXPECT_EQ(0, ComputeFreezeOwed(told, walked, 11, 17));
	ComputeFreezeRetake(walked, told, 11);
	EXPECT_EQ("..###...", freezetest_Read(walked, 10, 17));
	EXPECT_EQ(17, ComputeFreezeDiffers(told, walked));
	SnapFreezeHist first = freezetest_Of(12, ".##");
	EXPECT_EQ(11, ComputeFreezeDiffers(told, first));
	ComputeFreezeRetake(first, told, 11);
	EXPECT_EQ("###", freezetest_Read(first, 12, 14)) << "the walk's own first tic";
	EXPECT_EQ(19, ComputeFreezeDiffers(freezetest_Of(20, "."), freezetest_Of(10, "####......#")))
		<< "nothing is told of the tics before";
	EXPECT_EQ(17, ComputeFreezeDiffers(freezetest_Of(30, "."), walked)) << "told only past it";
	SnapFreezeHist none;
	ComputeFreezeReset(none);
	EXPECT_EQ(17, ComputeFreezeDiffers(none, walked));
	SnapFreezeHist old = freezetest_Of(10, "#");
	ComputeFreezeNote(old, 11, false);
	ComputeFreezeNote(old, 11 + SNAP_FREEZE_OWED, false);
	EXPECT_EQ(old.last, ComputeFreezeDiffers(freezetest_Of(10, ".."), old)) << "too long ago";
	EXPECT_EQ(-1, ComputeFreezeMended(-1, 3)) << "a frame with no end";
	EXPECT_EQ(7, ComputeFreezeMended(4, 3));
	EXPECT_EQ(1, ComputeFreezeMended(2, -3));
}

// [Kaori-Chani] Two freezers' blinks, one tic in twenty told late, walked by the mirrors' own clock
// a hundred times over: each skips about the server's count, and none late in a thaw.
TEST(SnapshotFreeze, LateRecordsNeverFreezeATicWellAfterTheThaw)
{
	static const int MAX_LATE = 6, BASE = 1000;
	const std::string blink = std::string(154, '#') + "..##############..##############"
		"..######..######..######..######..##..##..##..##..##..##..##..##";
	const std::string tics = std::string(40, '.') + blink + std::string(92, '.') + blink
		+ std::string(150, '.');
	const int count = (int)tics.size();
	std::mt19937 dice(6);
	int guessed = 0;
	for (int round = 0; round < 100; ++round)
	{
		SnapFreezeHist server, told, walked;
		ComputeFreezeReset(server);
		ComputeFreezeReset(told);
		ComputeFreezeReset(walked);
		std::vector<std::vector<int> > due(count + MAX_LATE + 1);
		std::vector<unsigned int> mask(count, 0);
		std::vector<bool> sent(count, false);
		int newest = BASE - 1, clock = BASE - 2, sentTic = -1;
		SnapFreezeDebt debt = { 0, 0 };
		for (int k = 0; k < count; ++k)
		{
			const int now = BASE + k;
			ComputeFreezeNote(server, now, tics[k] == '#');
			if ((sentTic < 0)
				|| ComputeFreezeSends(server, BASE + sentTic, tics[sentTic] == '#', now))
			{
				sent[k] = true;
				mask[k] = ComputeFreezeMask(server, now);
				sentTic = k;
			}
			due[k + (((dice() % 20) == 0) ? 1 + (int)(dice() % MAX_LATE) : 0)].push_back(k);
			for (size_t i = 0; i < due[k].size(); ++i)
			{
				const int at = due[k][i];
				if (sent[at])
					ComputeFreezeTake(told, BASE + at, mask[at]);
				newest = (BASE + at > newest) ? BASE + at : newest;
			}
			clock = ComputeMirrorClock(clock, 1, newest);
			for (int t = walked.bHave ? walked.last + 1 : clock; t <= clock; ++t)
				ComputeFreezeNote(walked, t, ComputeFreezeWalk(told, walked, t, debt));
		}
		for (int t = BASE + 2 * MAX_LATE; t <= walked.last; ++t)
		{
			const bool bFrozen = ComputeFreezeFrozen(walked, t);
			guessed += (bFrozen != ComputeFreezeFrozen(server, t)) ? 1 : 0;
			ASSERT_FALSE(bFrozen && (ComputeFreezeCount(server, t - 2 * MAX_LATE, t) == 0))
				<< "round " << round << " tic " << t - BASE;
		}
		EXPECT_NEAR(ComputeFreezeCount(server, BASE, walked.last),
			ComputeFreezeCount(walked, BASE, walked.last), 2 * MAX_LATE) << "round " << round;
	}
	EXPECT_GT(guessed, 100) << "the late records must lead to wrong guesses";
}

TEST(SnapshotFreeze, AStepIsReadAsWalkedWhereItWas)
{
	const SnapFreezeHist walked = freezetest_Of(20, "..##"), told = freezetest_Of(15, "####..#");
	EXPECT_TRUE(ComputeFreezeStep(walked, told, 18)) << "before the walk began, as told";
	EXPECT_FALSE(ComputeFreezeStep(walked, told, 21)) << "walked, though told frozen";
	EXPECT_TRUE(ComputeFreezeStep(walked, told, 22));
	EXPECT_TRUE(ComputeFreezeStep(walked, told, 24)) << "past the walk, as the last told";
	SnapFreezeHist none;
	ComputeFreezeReset(none);
	EXPECT_TRUE(ComputeFreezeStep(none, told, 21));
}

TEST(SnapshotFreeze, AStatesEndWaitsOutTheFrozenTics)
{
	const SnapFreezeHist h = freezetest_Of(100, "...####.##..");
	EXPECT_EQ(-1, ComputeFreezeLeaves(h, 99, -1, 120));
	EXPECT_EQ(102, ComputeFreezeLeaves(h, 99, 102, 120)) << "over before the freeze";
	EXPECT_EQ(110, ComputeFreezeLeaves(h, 99, 104, 120)) << "past both";
	EXPECT_EQ(106, ComputeFreezeLeaves(h, 99, 104, 104)) << "no tic past the clock counts";
	EXPECT_EQ(104, ComputeFreezeLeaves(h, 104, 104, 104)) << "none before the floor";
}

TEST(SnapshotFreeze, AnAgeLosesItsFrozenPartTheTicInProgressByItsShare)
{
	const SnapFreezeHist h = freezetest_Of(100, "..##..");
	EXPECT_EQ(0u, ComputeFreezeAgeMS(h, 100, 40, 50));
	EXPECT_EQ(10u, ComputeFreezeAgeMS(h, 100, 50, 50)) << "half of the first frozen tic";
	EXPECT_EQ(40u, ComputeFreezeAgeMS(h, 100, 80, 50));
	EXPECT_EQ(40u, ComputeFreezeAgeMS(h, 100, 115, 50)) << "the age runs on after the thaw";
	EXPECT_EQ(20u, ComputeFreezeAgeMS(h, 103, 500, 50));
	EXPECT_EQ(7u, ComputeFreezeAgeMS(freezetest_Of(100, "#"), 100, 7, 35)) << "all of it";
}

// [Kaori-Chani] A frozen span never passes the age it came from, whatever the tic rate rounds to.
TEST(SnapshotFreeze, AFrozenAgeNeverPassesTheAge)
{
	const SnapFreezeHist h = freezetest_Of(100, "#");
	for (unsigned int ms = 0; ms < 400; ++ms)
		ASSERT_EQ(ms, ComputeFreezeAgeMS(h, 100, ms, 35)) << ms;
}

TEST(SnapshotFreeze, ASpanSentKeepsOnlyTheTicsThatRan)
{
	const SnapFreezeHist h = freezetest_Of(100, "..##..");
	EXPECT_EQ(0u, ComputeFreezeThawed(h, 0, 105));
	EXPECT_EQ(2u, ComputeFreezeThawed(h, 2, 105));
	EXPECT_EQ(3u, ComputeFreezeThawed(h, 5, 105));
	EXPECT_EQ(0u, ComputeFreezeThawed(h, 2, 103));
	EXPECT_EQ(0xFFFFu, ComputeFreezeThawed(h, 0xFFFF, 105)) << "nothing was sent";
}

TEST(SnapshotFreeze, TheExemptAreTheFlaggedAndThePlayersThatHoldAFreezer)
{
	EXPECT_FALSE(ComputeFreezeExempt(false, false, false, false));
	EXPECT_TRUE(ComputeFreezeExempt(true, false, false, false));
	EXPECT_FALSE(ComputeFreezeExempt(false, true, false, false));
	EXPECT_TRUE(ComputeFreezeExempt(false, true, true, false));
	EXPECT_TRUE(ComputeFreezeExempt(false, true, false, true));
	EXPECT_FALSE(ComputeFreezeExempt(false, false, true, true)) << "no player";
}
