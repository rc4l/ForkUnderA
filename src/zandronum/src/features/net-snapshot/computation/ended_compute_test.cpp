// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include <gtest/gtest.h>

#include <map>
#include <set>
#include <utility>

#include "ended_compute.h"
#include "ack_compute.h"
#include "clock_compute.h"
#include "wall_compute.h"
#include "doomdef.h"	// [Kaori-Chani] TICRATE

using namespace zx::netsnapshot;

TEST(SnapshotEnded, ADeathRunsOnceAnOccupantAndNotInFlight)
{
	EXPECT_FALSE(ComputeEndRuns(true, false, 0, 7)) << "still on its way from the muzzle";
	EXPECT_TRUE(ComputeEndRuns(false, false, 0, 7));
	EXPECT_FALSE(ComputeEndRuns(false, true, 7, 7)) << "run already, by this mirror or one before";
	EXPECT_TRUE(ComputeEndRuns(false, true, 6, 7)) << "the id's next occupant";
	EXPECT_TRUE(ComputeEndRuns(false, false, 7, 7)) << "none run, whatever the generation reads";
}

TEST(SnapshotEnded, AMirrorIsHiddenOnceDrawnWhereItEnded)
{
	EXPECT_FALSE(ComputeEndHides(true, 0));
	EXPECT_FALSE(ComputeEndHides(false, 30)) << "drawn short of it";
	EXPECT_TRUE(ComputeEndHides(false, 0));
}

TEST(SnapshotEnded, ARecordIsKeptOnlyForWhatWouldBeMissed)
{
	EXPECT_TRUE(ComputeEndKept(false, true, false, false)) << "a flight no client was told of";
	EXPECT_FALSE(ComputeEndKept(true, true, false, false)) << "told, and nothing to run";
	EXPECT_FALSE(ComputeEndKept(false, false, false, false)) << "no flight and no Death";
	EXPECT_TRUE(ComputeEndKept(true, false, true, true)) << "a Death over in its tic, with a mark";
	EXPECT_FALSE(ComputeEndKept(true, false, true, false)) << "with nothing a mirror runs";
	EXPECT_FALSE(ComputeEndKept(true, false, false, true)) << "a Death that captures saw";
}

TEST(SnapshotEnded, AKeptRecordGoesOnceToldOrTooOld)
{
	EXPECT_FALSE(ComputeEndDrops(0, 0));
	EXPECT_FALSE(ComputeEndDrops(9, SNAP_END_LINGER));
	EXPECT_TRUE(ComputeEndDrops(9, SNAP_END_LINGER + 1));
	EXPECT_FALSE(ComputeEndDrops(SNAP_END_HOLD - 1, 0));
	EXPECT_TRUE(ComputeEndDrops(SNAP_END_HOLD, 0)) << "a client that never acks it";
}

TEST(SnapshotEnded, AKeptRecordGoesOutAgainOnItsFourthAndSeventhCaptures)
{
	for (unsigned int k = 1; k <= SNAP_END_HOLD; ++k)
		EXPECT_EQ((k == 4) || (k == 7), ComputeEndCopies(k)) << k;
}

TEST(SnapshotEnded, AnEndsPlaceIsDatedWhereItsStateBegan)
{
	EXPECT_EQ(100, ComputeEndTic(100, 100, 88)) << "the first copy";
	EXPECT_EQ(100, ComputeEndTic(106, 100, 88)) << "one three frames of loss later";
	EXPECT_EQ(100, ComputeEndTic(106, 100, 100)) << "a second one, which moves nothing";
	EXPECT_EQ(103, ComputeEndTic(106, 100, 103)) << "a place told since";
	EXPECT_EQ(106, ComputeEndTic(106, 107, 88));
}

TEST(SnapshotEnded, AFlightsSpawnAgeStaysOneAClientDraws)
{
	EXPECT_EQ(0, ComputeEndSpawnAge(100, 100, true, 35));
	EXPECT_EQ(12, ComputeEndSpawnAge(112, 100, false, 35));
	EXPECT_EQ(35, ComputeEndSpawnAge(135, 100, false, 35));
	EXPECT_EQ(0, ComputeEndSpawnAge(136, 100, false, 35)) << "past the horizon, as any record's";
	EXPECT_EQ(35, ComputeEndSpawnAge(136, 100, true, 35));
}

// [Kaori-Chani] Each jump comes back in order, those past the last taken as not taken.
TEST(SnapshotEnded, TurnsComeBackInOrder)
{
	const unsigned int taken[] = { 0, 2, 1, 0, 16, 0 }, named[] = { 1, 3, 1, 2, 16, 5 };
	SnapEndTurns t;
	ComputeTurnsStart(t);
	EXPECT_FALSE(t.bTold);
	for (int i = 0; i < 6; ++i)
		ASSERT_TRUE(ComputeTurnsAdd(t, taken[i], named[i]));
	EXPECT_TRUE(t.bTold);
	unsigned int value = t.value;
	for (int i = 0; i < 6; ++i)
		EXPECT_EQ(taken[i], ComputeTurnsTake(value, named[i])) << i;
	EXPECT_EQ(0u, ComputeTurnsTake(value, 1));
}

// [Kaori-Chani] As many as fit in the number, any not taken after them free.
TEST(SnapshotEnded, OnlyATakenTurnNeedsRoom)
{
	SnapEndTurns t;
	ComputeTurnsStart(t);
	for (int i = 0; i < 15; ++i)
		ASSERT_TRUE(ComputeTurnsAdd(t, 1, 1)) << i;
	EXPECT_EQ(0x7FFFu, t.value);
	EXPECT_FALSE(ComputeTurnsAdd(t, 1, 1)) << "the number that says none";
	for (int i = 0; i < 40; ++i)
		ASSERT_TRUE(ComputeTurnsAdd(t, 0, 1));
	EXPECT_EQ(0x7FFFu, t.value);
	EXPECT_FALSE(ComputeTurnsAdd(t, 1, 1));
}

namespace {
struct TurnState
{
	TurnState*	next;
	TurnState*	named[2];
};
struct TurnOps
{
	TurnState* next(TurnState* p) const { return p->next; }
	int named(TurnState* p, TurnState** out, int) const
	{
		int n = 0;
		while ((n < 2) && (p->named[n] != NULL))
		{
			out[n] = p->named[n];
			++n;
		}
		return n;
	}
};
}

// [Kaori-Chani] A path's jumps by the state each named, and none told of a path with no jump.
TEST(SnapshotEnded, APathTellsItsTurns)
{
	TurnState far = { NULL, { NULL, NULL } }, near = { NULL, { NULL, NULL } };
	TurnState last = { NULL, { &near, &far } };
	TurnState jumps = { &last, { &near, &far } }, head = { &jumps, { NULL, NULL } };
	SnapEndTurns t;
	TurnState* const taken[] = { &head, &jumps, &far };
	ASSERT_TRUE(ComputeEndTurns(taken, 3, TurnOps(), t));
	EXPECT_TRUE(t.bTold);
	EXPECT_EQ(2u, t.value);
	TurnState* const second[] = { &head, &jumps, &last, &near };
	ASSERT_TRUE(ComputeEndTurns(second, 4, TurnOps(), t));
	EXPECT_EQ(3u, t.value) << "the first not taken, the second to its first state";
	TurnState* const plain[] = { &near };
	ASSERT_TRUE(ComputeEndTurns(plain, 1, TurnOps(), t));
	EXPECT_FALSE(t.bTold);
}

// [Kaori-Chani] No turns where a mirror couldn't go the same way: an empty path, one that ends
// short of its Stop, one past what fits, and a jump to a state it doesn't name.
TEST(SnapshotEnded, APathAMirrorCantTakeTellsNone)
{
	TurnState other = { NULL, { NULL, NULL } }, jump = { &other, { &other, NULL } };
	TurnState odd = { &jump, { NULL, NULL } }, loop = { NULL, { &loop, NULL } };
	SnapEndTurns t;
	TurnState* const unnamed[] = { &odd, &other };
	EXPECT_FALSE(ComputeEndTurns(unnamed, 0, TurnOps(), t));
	EXPECT_FALSE(ComputeEndTurns(unnamed, 2, TurnOps(), t));
	EXPECT_FALSE(ComputeEndTurns(unnamed, 1, TurnOps(), t)) << "short of its Stop";
	TurnState* loops[17];
	for (int i = 0; i < 17; ++i)
		loops[i] = &loop;
	EXPECT_TRUE(ComputeEndTurns(loops, 16, TurnOps(), t));
	EXPECT_FALSE(ComputeEndTurns(loops, 17, TurnOps(), t)) << "sixteen taken";
}

// [Doruk-Aksoy] A Death that lasts tells its way only where a client effect stands ahead of its last branch, the state it rests in left out of the turns.
TEST(SnapshotEnded, ALastingDeathTellsItsWayOnlyForAnEffectAheadOfAJump)
{
	TurnState rest = { NULL, { NULL, NULL } }, branch = { &rest, { &rest, NULL } };
	TurnState other = { NULL, { NULL, NULL } };
	TurnState jump = { NULL, { &other, &branch } }, head = { &jump, { NULL, NULL } };
	TurnState* const path[] = { &head, &jump, &branch, &rest };
	SnapEndTurns t;
	auto only = [](const TurnState* p) { return [p](const TurnState* q) { return q == p; }; };
	EXPECT_TRUE(ComputeWayTold(path, 4, TurnOps(), only(&head), t));
	EXPECT_EQ(2u, t.value);
	EXPECT_TRUE(ComputeWayTold(path, 4, TurnOps(), only(&jump), t)) << "the jump's own frame";
	EXPECT_FALSE(ComputeWayTold(path, 4, TurnOps(), only(&branch), t)) << "told by its last branch";
	EXPECT_FALSE(ComputeWayTold(path, 4, TurnOps(), only(NULL), t));
	EXPECT_FALSE(ComputeWayTold(path, 2, TurnOps(), only(&head), t)) << "no jump taken yet";
	EXPECT_FALSE(ComputeWayTold(path, 1, TurnOps(), only(&head), t));
	TurnState* const odd[] = { &jump, &rest };
	EXPECT_FALSE(ComputeWayTold(odd, 2, TurnOps(), only(&jump), t)) << "a state it doesn't name";
}

// [Doruk-Aksoy] A mirror walks a told way back to the states before the last branch and that branch's first, and to none where the walk ends or runs long.
TEST(SnapshotEnded, AToldWayWalksToItsLastBranch)
{
	TurnState rest = { NULL, { NULL, NULL } }, far = { &rest, { &rest, NULL } };
	TurnState near = { NULL, { &rest, &far } }, jump = { NULL, { &near, NULL } };
	TurnState head = { &jump, { NULL, NULL } };
	TurnState* const path[] = { &head, &jump, &near, &far, &rest };
	SnapEndTurns t;
	ASSERT_TRUE(ComputeWayTold(path, 5, TurnOps(), [](const TurnState*) { return true; }, t));
	TurnState* out[8];
	unsigned int n = 0;
	EXPECT_EQ(&far, ComputeWayWalk(&head, t.value, TurnOps(), out, 8, n));
	ASSERT_EQ(3u, n);
	EXPECT_EQ(&head, out[0]);
	EXPECT_EQ(&jump, out[1]);
	EXPECT_EQ(&near, out[2]);
	EXPECT_EQ(NULL, ComputeWayWalk(&head, t.value, TurnOps(), out, 2, n)) << "past the most";
	EXPECT_EQ(NULL, ComputeWayWalk(&rest, 1u, TurnOps(), out, 8, n)) << "a chain that ends";
	EXPECT_EQ(NULL, ComputeWayWalk((TurnState*)NULL, 1u, TurnOps(), out, 8, n));
	EXPECT_EQ(0u, n);
}

// [Doruk-Aksoy] A told way runs once a Death, a later Death of the same actor again, and never with a seed.
TEST(SnapshotEnded, AToldWayRunsOnceADeath)
{
	EXPECT_TRUE(ComputeWayRuns(false, false, 0, 100));
	EXPECT_FALSE(ComputeWayRuns(false, true, 100, 100)) << "a copy";
	EXPECT_FALSE(ComputeWayRuns(false, true, 100, 90)) << "one from before";
	EXPECT_TRUE(ComputeWayRuns(false, true, 100, 101)) << "raised and killed again";
	EXPECT_FALSE(ComputeWayRuns(true, false, 0, 100)) << "an old corpse's";
}

// [Kaori-Chani] The way a state went, one that names its own next state told as going on to it.
TEST(SnapshotEnded, ATurnIsTheStateItWentTo)
{
	int next = 0, near = 0, far = 0, other = 0;
	int* const named[] = { &near, &far, &next };
	EXPECT_EQ(0u, ComputeTurnTo(&next, &next, named, 3));
	EXPECT_EQ(1u, ComputeTurnTo(&near, &next, named, 3));
	EXPECT_EQ(2u, ComputeTurnTo(&far, &next, named, 3));
	EXPECT_EQ(4u, ComputeTurnTo(&other, &next, named, 3));
	EXPECT_EQ(1u, ComputeTurnTo(&near, &next, named, 0));
}

namespace {
// [Kaori-Chani] A missile that ends on tic 100 of a stream cut for `cut` tics: the tic told as its
// record comes, 0 for never, and whether its mirror had flown on by then.
int CutRun(int cut, int from, int pingMS, bool& bFliesOn)
{
	const int hit = 100, oneWay = (pingMS * TICRATE + 1999) / 2000;
	const int hold = ComputeThingHold((unsigned int)pingMS);
	SnapHeard heard;
	const SnapDatagramMark start = { 1, true, true };
	ComputeHeardStart(heard, start, 1);
	unsigned int clientSeq = 1, history = 0, ackedSeq = 1, pendingFrom = 2;
	std::map<int, std::pair<unsigned int, unsigned int> > acks;
	std::set<int> told;
	bool bAgain = false;
	bFliesOn = false;
	for (int tic = 2; tic < hit + SNAP_END_HOLD + 40; ++tic)
	{
		if (acks.count(tic) && (ComputeLinkCut(tic, from, cut, 0) == false))
		{
			const unsigned int seq = acks[tic].first;
			const SnapAckRead rd = ComputeAckRead(true, ackedSeq, seq, (unsigned int)tic);
			for (; pendingFrom <= seq; ++pendingFrom)
			{
				const int verdict = ComputeAckVerdict(seq, acks[tic].second, rd.bCanReadBits,
					pendingFrom);
				if (verdict == SNAP_ACK_WAIT)
					break;
				if ((verdict != SNAP_ACK_DELIVERED) && told.count((int)pendingFrom))
					bAgain = true;
			}
			ackedSeq = seq;
		}
		const unsigned int captures = (tic < hit) ? 0u : (unsigned int)(tic - hit + 1);
		if ((captures > 0) && (captures <= SNAP_END_HOLD)
			&& (bAgain || (captures == 1) || ComputeEndCopies(captures)))
		{
			told.insert(tic);
			bAgain = false;
		}
		const int came = tic - oneWay;
		if ((came < 2) || ComputeLinkCut(came, from, cut, 0))
			continue;
		const SnapDatagramMark mark = { (unsigned int)came, true, true };
		ComputeHeardTake(heard, mark, came);
		ComputeAckFold((unsigned int)came, clientSeq, history);
		acks[tic + oneWay] = std::make_pair(clientSeq, history);
		if (told.count(came))
			return came;
		bFliesOn = bFliesOn || (hit <= ComputeHeardSettled(heard, came, hold));
	}
	return 0;
}
}

// [Kaori-Chani] Cuts up to 1.3 seconds, at every tic of them a missile may hit on, at three pings:
// its record always comes, and before its mirror gives up waiting at the hit.
TEST(SnapshotEnded, ACutLinkLosesNoDeathAndLetsNoMissileFlyOn)
{
	const int pings[] = { 100, 150, 250 };
	for (int p = 0; p < 3; ++p)
		for (int cut = 1; cut <= 45; ++cut)
			for (int before = 0; before < cut; ++before)
			{
				bool bFliesOn = false;
				ASSERT_NE(0, CutRun(cut, 100 - before, pings[p], bFliesOn))
					<< pings[p] << " ms, " << cut << " tics, the hit " << before << " in";
				ASSERT_FALSE(bFliesOn)
					<< pings[p] << " ms, " << cut << " tics, the hit " << before << " in";
			}
}
