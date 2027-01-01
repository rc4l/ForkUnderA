// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "ended_compute.h"
#include "ack_compute.h"
#include "clock_compute.h"
#include "wall_compute.h"
#include "doomdef.h"	// [Kaori-Chani] TICRATE
#include "features/subtic/computation/subtic_compute.h"	// [Doruk-Aksoy] fractional stays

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

namespace {
// [Kaori-Chani] A state of a small chain: its next, a state it names, its tics, and what it is.
struct LastState
{
	LastState*	pNext;
	LastState*	pNamed;
	int			tics;
	bool		bMakes;
	bool		bStops;
	bool		bBlind;		// [Kaori-Chani] a jump no client can draw
};
struct LastOps
{
	LastState* next(LastState* p) const { return p->pNext; }
	int named(LastState* p, LastState** out, int) const
	{
		out[0] = p->pNamed;
		return (p->pNamed != NULL) ? 1 : 0;
	}
	bool instant(const LastState* p) const { return p->tics == 0; }
	bool makes(const LastState* p) const { return p->bMakes; }
	bool blind(const LastState* p) const { return p->bBlind; }
	int stay(const LastState* p) const { return p->tics; }
	bool own(const LastState* p) const { return p->bStops; }
	// [Kaori-Chani] A named state is jumped to on an even tic, as a synced draw goes by the tic.
	bool passes(const LastState* p, int tic, LastState*& pOn) const
	{
		pOn = ((tic % 2) == 0) ? p->pNamed : NULL;
		return p->bStops == false;
	}
	int tics(const LastState* p) const { return p->tics; }
};
int Left(LastState* p, int left, int most, int* pVisited = NULL, int* pLastAt = NULL)
{
	int visited = 0, at = -1;
	const int over = ComputeLastLeft(p, left, most, LastOps(),
		[&](LastState*, int tic) { ++visited; at = tic; });
	if (pVisited != NULL)
		*pVisited = visited;
	if (pLastAt != NULL)
		*pLastAt = at;
	return over;
}
}

TEST(SnapshotEnded, LastFramesAreLookedAtByEveryJumpInThem)
{
	LastState timed = { NULL, NULL, 5, true, false };
	LastState b = { NULL, NULL, 0, true, false };
	LastState a = { &timed, &b, 0, false, false };
	EXPECT_EQ(SNAPLAST_STOPS | SNAPLAST_MAKES | SNAPLAST_JUMPS | SNAPLAST_NEAR,
		ComputeLastFound(&a, LastOps()));
	a.pNamed = NULL;
	EXPECT_EQ(0u, ComputeLastFound(&a, LastOps())) << "on to a timed state, whose effect is told";
	a.pNamed = &timed;
	EXPECT_EQ(SNAPLAST_JUMPS | SNAPLAST_NEAR, ComputeLastFound(&a, LastOps())) << "a jump to one";
	LastState loop = { &a, &loop, 0, false, false };
	a.pNext = &loop;
	EXPECT_EQ(SNAPLAST_JUMPS | SNAPLAST_NEAR, ComputeLastFound(&a, LastOps()))
		<< "instant states in a ring end";
	EXPECT_EQ(0u, ComputeLastFound(&timed, LastOps())) << "not one of them itself";
	timed.pNamed = &b;
	timed.bBlind = true;
	const unsigned int all = SNAPLAST_STOPS | SNAPLAST_MAKES | SNAPLAST_JUMPS | SNAPLAST_NEAR;
	EXPECT_EQ(all | SNAPLAST_BLIND, ComputeLastFound(&timed, LastOps()))
		<< "but for its own jump, to one that ends in the same tic";
	EXPECT_EQ(all | SNAPLAST_BLIND, ComputeLastFound(&a, LastOps())) << "and from ahead of it";
	timed.bBlind = false;
	EXPECT_EQ(all, ComputeLastFound(&a, LastOps()));
	a.bBlind = true;
	EXPECT_EQ(all | SNAPLAST_BLIND, ComputeLastFound(&a, LastOps()));
	b.pNext = &loop;
	loop.pNext = &loop;
	loop.pNamed = NULL;
	b.bMakes = timed.bMakes = false;
	timed.pNext = &loop;
	EXPECT_EQ(SNAPLAST_JUMPS | SNAPLAST_BLIND, ComputeLastFound(&a, LastOps())) << "no Stop near";
}

// [Kaori-Chani] A Stop is as near as the shortest way to it, by a jump or on through a stay.
TEST(SnapshotEnded, AWayEndsWhereSomeWayOnMakesSomethingAndStops)
{
	LastState rest = { NULL, NULL, 1, false, false, false };
	LastState far = { NULL, NULL, 40, false, false, false };
	LastState a = { &rest, &far, 0, true, false, true };
	EXPECT_TRUE(ComputeWayEnds(&a, 35, LastOps()));
	EXPECT_FALSE(ComputeWayEnds(&a, 0, LastOps())) << "a tic too far";
	a.pNext = &far;
	EXPECT_FALSE(ComputeWayEnds(&a, 35, LastOps()));
	a.pNamed = &rest;
	EXPECT_TRUE(ComputeWayEnds(&a, 35, LastOps())) << "by its jump";
	a.bMakes = false;
	EXPECT_FALSE(ComputeWayEnds(&a, 35, LastOps())) << "nothing made on the way";
	rest.bMakes = true;
	EXPECT_TRUE(ComputeWayEnds(&a, 35, LastOps()));
	rest.tics = -1;
	EXPECT_FALSE(ComputeWayEnds(&a, 35, LastOps())) << "at rest for good";
	rest.tics = 5;
	LastState slow = { &rest, &rest, 34, true, false, false };
	a.pNext = &slow;
	a.pNamed = NULL;
	EXPECT_TRUE(ComputeWayEnds(&a, 5, LastOps())) << "a jump leaves a stay as it begins";
	slow.pNamed = NULL;
	EXPECT_FALSE(ComputeWayEnds(&a, 35, LastOps()));
	EXPECT_TRUE(ComputeWayEnds(&a, 39, LastOps()));
	// [Kaori-Chani] Met first by a long way on, the rest is still as near as the short one has it.
	LastState hop = { &rest, NULL, 1, false, false, false };
	LastState start = { &slow, &hop, 0, false, false, true };
	EXPECT_TRUE(ComputeWayEnds(&start, 6, LastOps()));
	std::vector<LastState> chain(80, LastState());
	for (size_t k = 0; k < chain.size(); ++k)
		chain[k].pNext = (k + 1 < chain.size()) ? &chain[k + 1] : NULL;
	chain[0].bMakes = true;
	EXPECT_FALSE(ComputeWayEnds(&chain[0], 35, LastOps())) << "more states than it looks at";
	EXPECT_TRUE(ComputeWayEnds(&chain[20], 35, LastOps()) == false) << "nothing made";
}

TEST(SnapshotEnded, AWayIsNotedPastAJumpNoClientDraws)
{
	EXPECT_TRUE(ComputeWayNoted(SNAPLAST_JUMPS | SNAPLAST_BLIND | SNAPLAST_NEAR, true));
	EXPECT_FALSE(ComputeWayNoted(SNAPLAST_JUMPS | SNAPLAST_NEAR, true)) << "a client draws it";
	EXPECT_TRUE(ComputeWayNoted(SNAPLAST_JUMPS | SNAPLAST_NEAR, false)) << "where none is drawn";
	EXPECT_FALSE(ComputeWayNoted(SNAPLAST_JUMPS | SNAPLAST_BLIND, true)) << "no Stop near";
	EXPECT_FALSE(ComputeWayNoted(SNAPLAST_BLIND | SNAPLAST_NEAR, true)) << "a block, and no jump";
}

TEST(SnapshotEnded, AWayIsKeptTillEveryClientHasHeardOfIt)
{
	EXPECT_TRUE(ComputeWayKept(100, 100, false));
	EXPECT_TRUE(ComputeWayKept(100, 104, false)) << "heard, and its mirror maybe not visited";
	EXPECT_FALSE(ComputeWayKept(100, 105, false));
	EXPECT_TRUE(ComputeWayKept(100, 105, true));
	EXPECT_TRUE(ComputeWayKept(100, 135, true));
	EXPECT_FALSE(ComputeWayKept(100, 136, true)) << "and no longer";
	EXPECT_FALSE(ComputeWayKept(101, 100, true));
}

namespace {
void Enter(SnapWay<LastState>& way, LastState& p, int tic, bool bStart = false)
{
	ComputeWayEnter(way, &p, tic, p.tics, bStart);
}
int From(const SnapWay<LastState>& way, int oldest, SnapEndTurns& t, unsigned int most = 16)
{
	return ComputeWayFrom(way, most, [oldest](int tic) { return tic >= oldest; }, LastOps(), t);
}
}

TEST(SnapshotEnded, AWayIsToldFromItsFirstStartAMirrorCanGo)
{
	LastState c = { NULL, NULL, 0, true, false, false };
	LastState rest = { &c, NULL, 2, false, false, false };
	LastState b = { &rest, NULL, 0, true, false, false };
	LastState jump = { &c, &b, 0, false, false, true };
	LastState a = { &jump, NULL, 0, true, false, false };
	SnapWay<LastState> way;
	way.count = 0;
	SnapEndTurns t;
	Enter(way, a, 99);
	EXPECT_EQ(0u, way.count) << "none begun";
	Enter(way, a, 100, true);
	Enter(way, jump, 100);
	Enter(way, b, 100);
	Enter(way, rest, 100);
	Enter(way, c, 102);
	EXPECT_EQ(0, From(way, 100, t));
	EXPECT_EQ(1u, t.value) << "the jump taken";
	EXPECT_EQ(-1, From(way, 101, t)) << "too long ago";
	way.tics[4] = 103;
	EXPECT_EQ(-1, From(way, 100, t)) << "a rest a mirror would date a tic short";
	way.starts[4] = true;
	EXPECT_EQ(4, From(way, 100, t)) << "the next start does";
	EXPECT_EQ(0u, t.value);
	way.tics[4] = 102;
	rest.bStops = true;
	EXPECT_EQ(4, From(way, 100, t)) << "a check a mirror makes itself";
	rest.bStops = false;
	way.states[2] = &a;
	EXPECT_EQ(4, From(way, 100, t)) << "a state the jump doesn't name";
	way.states[2] = &b;
	EXPECT_EQ(0, From(way, 100, t, 5));
	EXPECT_EQ(4, From(way, 100, t, 4)) << "its first further back than a mirror remembers";
	way.states[4] = &a;
	a.pNext = NULL;
	EXPECT_EQ(4, From(way, 100, t, 4)) << "no way back to it by the rest";
	rest.pNext = &a;
	way.starts[4] = false;
	EXPECT_EQ(-1, From(way, 100, t, 4)) << "and none on from it";
}

// [Kaori-Chani] A loop's states come again, so a way longer than a mirror remembers is still told.
TEST(SnapshotEnded, ALoopsWayIsToldWholeAndTheOldestPassesGo)
{
	LastState jump = { NULL, NULL, 0, false, false, true };
	LastState out = { NULL, NULL, 0, true, false, false };
	LastState show = { &jump, NULL, 1, false, false, false };
	jump.pNext = &show;
	jump.pNamed = &out;
	SnapWay<LastState> way;
	way.count = 0;
	SnapEndTurns t;
	for (int tic = 100; tic < 110; ++tic)
	{
		Enter(way, jump, tic, true);
		Enter(way, show, tic);
	}
	Enter(way, jump, 110, true);
	Enter(way, out, 110);
	EXPECT_EQ(0, From(way, 0, t, 16));
	EXPECT_EQ(1024u, t.value) << "the eleventh jump taken";
	EXPECT_EQ(8, From(way, 104, t, 16));
	for (int tic = 111; way.tics[0] == 100; ++tic)
		Enter(way, jump, tic, true);
	EXPECT_EQ((unsigned int)SNAP_WAY_STATES - 1, way.count) << "one pass went for the new state";
	EXPECT_EQ(101, way.tics[0]);
	way.count = SNAP_WAY_STATES;
	for (unsigned int k = 0; k < way.count; ++k)
		way.starts[k] = false;
	Enter(way, show, 300);
	EXPECT_EQ(0u, way.count) << "no start left in it";
	Enter(way, jump, 300, true);
	EXPECT_EQ(1u, way.count);
}

TEST(SnapshotEnded, AWayIsNotedOnlyWhereAClientCantTellIt)
{
	const unsigned int ends = SNAPLAST_STOPS | SNAPLAST_MAKES;
	EXPECT_FALSE(ComputeLastNoted(ends, false)) << "it runs them itself";
	EXPECT_TRUE(ComputeLastNoted(ends | SNAPLAST_JUMPS, false));
	EXPECT_TRUE(ComputeLastNoted(ends, true)) << "a script sent it there";
	EXPECT_FALSE(ComputeLastNoted(SNAPLAST_STOPS | SNAPLAST_JUMPS, true)) << "nothing to make";
	EXPECT_FALSE(ComputeLastNoted(SNAPLAST_MAKES | SNAPLAST_JUMPS, true)) << "it never ends";
}

// [MGOOOOOO] The last frames a mirror would make at another angle or place, down another way or not at all are told.
TEST(SnapshotEnded, LastFramesAMirrorCantMakeRightAreTold)
{
	EXPECT_FALSE(ComputeLastTold(false, false, false, true)) << "down its own chain, as it stood";
	EXPECT_FALSE(ComputeLastTold(false, true, true, false)) << "a branch whose way is noted";
	EXPECT_TRUE(ComputeLastTold(false, true, false, true)) << "a branch nobody noted";
	EXPECT_TRUE(ComputeLastTold(true, false, false, true)) << "turned on its own chain";
	EXPECT_TRUE(ComputeLastTold(true, true, true, false)) << "turned on a noted way";
	EXPECT_TRUE(ComputeLastTold(false, false, false, false)) << "a chain too long for a client, or with a frame it stops at";
}

// [MGOOOOOO] A walk, a fall and a stand are where an actor's place and velocity lead, and a warp or a bounce isn't.
TEST(SnapshotEnded, OnlySomethingPutThereMovedInItsLastTic)
{
	const fixed_t U = 65536, was[3] = { 100 * U, -200 * U, 0 }, still[3] = { 0, 0, 0 }, flies[3] = { 20 * U, -30 * U, 0 };
	const fixed_t beside[3] = { 108 * U, -208 * U, 8 * U }, gone[3] = { 120 * U, -230 * U, 0 }, up[3] = { 100 * U, -200 * U, 9 * U }, back[3] = { 60 * U, -200 * U, 0 };
	EXPECT_FALSE(ComputeLastMoved(was, still, was));
	EXPECT_FALSE(ComputeLastMoved(was, still, beside)) << "within the reach";
	EXPECT_TRUE(ComputeLastMoved(was, still, up)) << "past it";
	EXPECT_FALSE(ComputeLastMoved(was, flies, gone)) << "flown there";
	EXPECT_TRUE(ComputeLastMoved(was, still, gone)) << "put there";
	EXPECT_TRUE(ComputeLastMoved(was, flies, back)) << "back from where it flew";
	EXPECT_TRUE(ComputeLastMoved(was, flies, was)) << "held by a wall";
}

TEST(SnapshotEnded, TheTicsToAStopAreEveryStatesOnTheWay)
{
	LastState b = { NULL, NULL, 0, true, false };
	LastState d = { &b, NULL, 6, false, false };
	LastState c = { &d, NULL, 9, false, false };
	int visited = 0, at = 0;
	EXPECT_EQ(9, Left(&c, 3, 35, &visited, &at));
	EXPECT_EQ(2, visited);
	EXPECT_EQ(9, at) << "the last frame's tic";
	EXPECT_EQ(2, Left(&d, 2, 35, &visited));
	EXPECT_EQ(1, visited);
	EXPECT_EQ(0, Left(&b, 0, 35)) << "at its Stop";
	EXPECT_EQ(8, Left(&c, 2, 8));
	EXPECT_EQ(-1, Left(&c, 3, 8)) << "further off than asked";
	EXPECT_EQ(-1, Left(&b, 9, 8));
	EXPECT_EQ(-1, Left(&c, -1, 35)) << "at rest";
	d.tics = -1;
	EXPECT_EQ(-1, Left(&c, 3, 35)) << "a rest on the way";
	d.tics = 6;
	d.bStops = true;
	EXPECT_EQ(-1, Left(&c, 3, 35)) << "a state only a server runs";
	EXPECT_EQ(6, Left(&d, 6, 35)) << "but not the one it is in";
	d.bStops = false;
	LastState e = { NULL, NULL, 4, true, false };
	b.pNamed = &e;
	EXPECT_EQ(14, Left(&c, 4, 35, &visited, &at)) << "a jump taken on its tic";
	EXPECT_EQ(3, visited);
	EXPECT_EQ(10, at);
	EXPECT_EQ(9, Left(&c, 3, 35, &visited)) << "and not on another";
	EXPECT_EQ(2, visited);
	b.pNamed = NULL;
	b.pNext = &b;
	EXPECT_EQ(-1, Left(&c, 3, 35)) << "an instant loop";
}

TEST(SnapshotEnded, ALeaveIsAnEndWhenItsFramesWereDue)
{
	EXPECT_TRUE(ComputeLastRuns(100, 100, false));
	EXPECT_TRUE(ComputeLastRuns(60, 100, false)) << "heard late";
	EXPECT_TRUE(ComputeLastRuns(100 + SNAP_LAST_EARLY, 100, false)) << "its stay cut short";
	EXPECT_FALSE(ComputeLastRuns(101 + SNAP_LAST_EARLY, 100, false)) << "removed";
	EXPECT_TRUE(ComputeLastRuns(100, 100, true));
	EXPECT_FALSE(ComputeLastRuns(101, 100, true)) << "an item picked up";
	EXPECT_EQ(60, ComputeLastTic(60, 100));
	EXPECT_EQ(100, ComputeLastTic(109, 100));
	// [Kaori-Chani] One removed untold can't pass for an end till its leave is this late.
	EXPECT_GT(SNAP_LAST_WITHIN - SNAP_LAST_EARLY, 20);
}

// [Kaori-Chani] A script may stretch the last stay, told as a client's walk would be past it, and
// that record be lost; a leave lost on that tic comes again, but only once the server knows it.
TEST(SnapshotEnded, AWalksEndWaitsForALeaveTooSoonToBeOneSentAgain)
{
	const unsigned int lag = 5;
	const auto stream = [lag](int to, const std::set<int>& lost)
	{
		SnapHeard heard = {};
		for (int tic = 1; tic <= to; ++tic)
		{
			const SnapDatagramMark mark = { (unsigned int)tic, true, true, lag };
			if (tic == 1)
				ComputeHeardStart(heard, mark, tic);
			else if (lost.count(tic) == 0)
				ComputeHeardTake(heard, mark, tic);
		}
		return heard;
	};
	const SnapHeard clean = stream(200, {});
	EXPECT_EQ(199, ComputeLastOver(clean, 190, 199, 0)) << "there till the leave";
	EXPECT_EQ(199, ComputeLastOver(clean, 199, 199, 0)) << "due as it left";
	EXPECT_EQ(205, ComputeLastOver(clean, 205, 199, 0)) << "due later: removed, or cut short";
	EXPECT_EQ(199, ComputeLastOver(clean, 20, 199, 0)) << "past the tics kept";
	EXPECT_EQ(190, ComputeLastOver(clean, 190, 199, 200)) << "a death's copies held the leave";
	EXPECT_EQ(199, ComputeLastOver(clean, 190, 199, 199));
	const int again = (int)lag + SNAP_REORDER_WINDOW;
	EXPECT_EQ(199, ComputeLastOver(stream(200, { 191 }), 190, 199, 0))
		<< "too soon for a leave sent again";
	EXPECT_EQ(189 + again, ComputeLastOver(stream(190 + again, { 191 }), 190, 189 + again, 0));
	EXPECT_EQ(190, ComputeLastOver(stream(191 + again, { 191 }), 190, 190 + again, 0))
		<< "the leave was lost";
	EXPECT_EQ(190 + again, ComputeLastOver(stream(191 + again, { 192 }), 190, 190 + again, 0));
	EXPECT_EQ(191, ComputeLastOver(stream(192 + again, { 192 }), 190, 191 + again, 0))
		<< "a walk a tic early";
	SnapHeard unknown = stream(191 + again, { 191 });
	unknown.lag = SNAP_ACK_LAG_NONE;
	EXPECT_EQ(190 + again, ComputeLastOver(unknown, 190, 190 + again, 0)) << "none acked yet";
}

namespace {
// [Doruk-Aksoy] features/subtic: LastOps whose tics are quarters under a factor, each timed in turn from the carry the one before left, as the engine's walks are.
struct QuarterOps : LastOps
{
	int32_t		factor;
	mutable int	carry;
	QuarterOps(int32_t f, int c) : factor(f), carry(c) {}
	int tics(const LastState* p) const
	{
		const zx::subtic::FrameTics ft = zx::subtic::ComputeFrameTics(
			(int64_t)p->tics * (zx::subtic::kOne / 4), factor, carry);
		carry = ft.carry;
		return ft.tics;
	}
};
}

// [Doruk-Aksoy] features/subtic: a walk to a Stop meets each frame on the tic the carry of those before it gives, a frame that fits in the carry on the same one.
TEST(SnapshotEnded, FramesOfPartOfATicAreMetOnTheTicTheirCarryGives)
{
	LastState d = { NULL, NULL, 1, true, false };
	LastState c = { &d, NULL, 1, true, false };
	LastState b = { &c, NULL, 2, true, false };
	LastState a = { &b, NULL, 1, false, false };
	const auto walk = [&](int32_t factor, int carry, int over)
	{
		std::vector<int> at;
		EXPECT_EQ(over, ComputeLastLeft(&a, 3, 35, QuarterOps(factor, carry),
			[&](LastState*, int tic) { at.push_back(tic); }));
		return at;
	};
	const int one = zx::subtic::kOne;
	EXPECT_EQ((std::vector<int>{ 3, 4, 4 }), walk(one, 0, 4)) << "a tic in all";
	EXPECT_EQ((std::vector<int>{ 3, 3, 4 }), walk(one, one / 2, 4)) << "the half left over";
	EXPECT_EQ((std::vector<int>{ 3, 5, 6 }), walk(one * 4, 0, 7)) << "slowed to whole tics";
	EXPECT_EQ((std::vector<int>{ 3, 3, 3 }), walk(one / 4, one / 2, 3)) << "sped into one tic";
}

// [Doruk-Aksoy] features/subtic: a chain dead-ends where the carry lets one tic run all of it to its Stop, and rests where a frame doesn't fit or it loops.
TEST(SnapshotEnded, AChainDeadEndsWhereOneTicRunsItToItsStop)
{
	LastState d = { NULL, NULL, 1, true, false };
	LastState c = { &d, NULL, 1, true, false };
	const auto ends = [&](LastState* p, int32_t factor, int carry, int& asked)
	{
		const QuarterOps ops(factor, carry);
		asked = 0;
		return ComputeDeadEnds(p, [&](LastState* q) { return ops.next(q); },
			[&](LastState* q) { ++asked; return ops.tics(q) == 0; });
	};
	const int one = zx::subtic::kOne;
	int asked = 0;
	EXPECT_TRUE(ends(&c, one, one / 2, asked)) << "both fit in the half left over";
	EXPECT_EQ(2, asked);
	EXPECT_FALSE(ends(&c, one, one / 4, asked)) << "the second doesn't";
	EXPECT_EQ(2, asked);
	EXPECT_FALSE(ends(&c, one, 0, asked)) << "nothing left over, so the first rests";
	EXPECT_EQ(1, asked);
	EXPECT_TRUE(ends(&c, one / 4, one / 8, asked)) << "sped into it";
	EXPECT_TRUE(ends(NULL, one, 0, asked)) << "already at its Stop";
	LastState loop = { NULL, NULL, 0, false, false };
	loop.pNext = &loop;
	EXPECT_FALSE(ends(&loop, one, 0, asked)) << "never comes to one";
	EXPECT_EQ(1, asked);
}

// [MGOOOOOO] However many instant frames lead to the Stop, and a loop of them wherever the chain comes into it.
TEST(SnapshotEnded, AChainDeadEndsHoweverManyFramesLeadToItsStop)
{
	std::vector<LastState> f(300, LastState{ NULL, NULL, 0, false, false });
	for (int k = 0; k < 299; ++k)
		f[k].pNext = &f[k + 1];
	const auto next = [](LastState* p) { return p->pNext; };
	const LastState* pLasts = NULL;
	const auto passes = [&](LastState* p) { return p != pLasts; };
	EXPECT_TRUE(ComputeDeadEnds(&f[0], next, passes));
	pLasts = &f[298];
	EXPECT_FALSE(ComputeDeadEnds(&f[0], next, passes)) << "one that lasts";
	pLasts = NULL;
	f[299].pNext = &f[0];
	EXPECT_FALSE(ComputeDeadEnds(&f[0], next, passes)) << "round to its start";
	f[299].pNext = &f[250];
	EXPECT_FALSE(ComputeDeadEnds(&f[0], next, passes)) << "round to one on the way";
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

// [MGOOOOOO] What an end tells its mirrors to run, which no other message may tell again.
TEST(SnapshotEnded, AnEndTellsItsPathOrTheChainFromItsHead)
{
	TurnState last = { NULL, { NULL, NULL } }, second = { &last, { NULL, NULL } }, head = { &second, { NULL, NULL } };
	TurnState jumped = { NULL, { NULL, NULL } };
	TurnState* const path[] = { &head, &jumped };
	const auto next = [](TurnState* p) { return p->next; };
	TurnState* out[4];
	unsigned int n = ComputeEndStates(path, 2, &head, 4, next, out);
	ASSERT_EQ(2u, n) << "a path tells its own states alone";
	EXPECT_TRUE(ComputeEndTakes(out, n, &head));
	EXPECT_FALSE(ComputeEndTakes(out, n, &second));
	EXPECT_TRUE(ComputeEndTakes(out, n, &jumped)) << "where the path jumped to";
	EXPECT_FALSE(ComputeEndTakes(out, n, &jumped)) << "run once, so told once more";
	EXPECT_EQ(0u, n);
	EXPECT_EQ(1u, ComputeEndStates(path, 2, &head, 1, next, out)) << "a path past the most";
	TurnState* const* const none = NULL;
	ASSERT_EQ(3u, ComputeEndStates(none, 0, &head, 4, next, out)) << "down the chain";
	EXPECT_EQ(&last, out[2]);
	EXPECT_EQ(2u, ComputeEndStates(none, 0, &head, 2, next, out)) << "past the most";
	EXPECT_EQ(0u, ComputeEndStates(none, 0, (TurnState*)NULL, 4, next, out)) << "no head";
}

// [MGOOOOOO] A way from an earlier tic tells how far on its actor's last is, and whether that one's frames are told by themselves.
TEST(SnapshotEnded, AWayTellsHowFarOnItsActorEnded)
{
	EXPECT_EQ(3u, ComputeEndSpan(true, false, false, 100, 103));
	const unsigned int apart = ComputeEndSpan(true, true, false, 100, 103);
	EXPECT_EQ(3u | SNAP_END_APART, apart);
	EXPECT_EQ(3, ComputeSpanTics(apart));
	EXPECT_EQ(3u | SNAP_END_DIED, ComputeEndSpan(true, false, true, 100, 103)) << "one that died first";
	const unsigned int both = ComputeEndSpan(true, true, true, 100, 103);
	EXPECT_EQ(3u | SNAP_END_APART | SNAP_END_DIED, both);
	EXPECT_EQ(3, ComputeSpanTics(both));
	EXPECT_EQ(0u, ComputeEndSpan(true, true, true, 103, 103)) << "a way of that tic alone";
	EXPECT_EQ(0u, ComputeEndSpan(false, true, true, 100, 103)) << "no way";
	EXPECT_EQ(0, ComputeSpanTics(0));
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

// [MGOOOOOO] A record read with its actor's leave ages to the last tic it was there on.
TEST(SnapshotEnded, ALeftRecordAgesToItsActorsLastTic)
{
	EXPECT_EQ(5, ComputeLeftAge(5, 0)) << "a present one's";
	EXPECT_EQ(3, ComputeLeftAge(5, 2));
	EXPECT_EQ(0, ComputeLeftAge(2, 2)) << "entered on that tic";
	EXPECT_EQ(0, ComputeLeftAge(1, 2)) << "a freezer's tics may be no part of its age";
}

namespace {
// [MGOOOOOO] States whose jumps are taken on the tics of `drawn`, one that can't be told among them where `told` is false.
struct DrawnOps
{
	std::vector<int> drawn;
	bool told = true;
	LastState* next(LastState* p) const { return p->pNext; }
	int tics(LastState* p) const { return p->tics; }
	bool passes(LastState* p, int at, LastState*& pOn) const
	{
		const bool bGoes = (p->pNamed != NULL) && (std::count(drawn.begin(), drawn.end(), at) > 0);
		pOn = bGoes ? p->pNamed : NULL;
		return told || (p->pNamed == NULL);
	}
};
}

// [MGOOOOOO] The way from a mirror's state to a record's, each jump by its own tic's draw: a loop that jumps back to its first frame has a longer chain there too.
TEST(SnapshotEnded, TheWayOnGoesByEachTicsDraws)
{
	LastState b = { NULL, NULL, 2, false, false };
	LastState jump = { &b, NULL, 0, false, false };
	LastState a = { &jump, NULL, 1, false, false };
	b.pNext = &a;
	jump.pNamed = &a;
	const LastState* path[8];
	bool jumped[8];
	int at[8];
	DrawnOps ops;
	const auto way = [&](int tic, int max = 8) { return ComputeWayOn(&a, &a, tic, ops, path, jumped, at, max); };
	ops.drawn = { 0, 1 };
	ASSERT_EQ(3, way(1)) << "two laps of a tic";
	EXPECT_EQ((std::vector<const LastState*>{ &jump, &a, &jump }), std::vector<const LastState*>(path, path + 3));
	EXPECT_EQ((std::vector<bool>{ true, false, true }), std::vector<bool>(jumped, jumped + 3));
	EXPECT_EQ((std::vector<int>{ 0, 0, 1 }), std::vector<int>(at, at + 3));
	EXPECT_EQ(1, way(0)) << "the first of them alone";
	ASSERT_EQ(6, way(4)) << "then past the jump and through b";
	EXPECT_EQ(&b, path[5]);
	EXPECT_EQ(2, at[5]);
	EXPECT_EQ(-1, way(3)) << "it is in b then";
	EXPECT_EQ(-1, way(4, 5)) << "more states than fit";
	ops.told = false;
	EXPECT_EQ(-1, way(0)) << "a jump no client can tell";
	b.tics = -1;
	ops = DrawnOps();
	EXPECT_EQ(-1, way(4)) << "it rests in b";
	b.tics = 2;
	b.pNext = NULL;
	EXPECT_EQ(-1, way(9)) << "it ends after b";
}

// [MGOOOOOO] A frame whose jump is taken is left on the tic it was entered, whatever its stay.
TEST(SnapshotEnded, ATakenJumpLeavesItsFrameAtOnce)
{
	LastState jump = { NULL, NULL, 1, false, false };
	LastState a = { &jump, NULL, 1, false, false };
	jump.pNext = &a;
	jump.pNamed = &a;
	const LastState* path[8];
	bool jumped[8];
	int at[8];
	DrawnOps ops;
	ops.drawn = { 0 };
	EXPECT_EQ(1, ComputeWayOn(&a, &a, 0, ops, path, jumped, at, 8));
	EXPECT_TRUE(jumped[0]);
	ASSERT_EQ(3, ComputeWayOn(&a, &a, 2, ops, path, jumped, at, 8)) << "the next one stays";
	EXPECT_FALSE(jumped[2]);
	jump.tics = -1;
	EXPECT_EQ(1, ComputeWayOn(&a, &a, 0, ops, path, jumped, at, 8)) << "nor does it rest in one that would";
	EXPECT_EQ(-1, ComputeWayOn(&a, &a, 2, ops, path, jumped, at, 8));
	LastState end = { NULL, NULL, 2, true, false };
	jump = { &end, &end, 5, false, false };
	EXPECT_EQ(2, Left(&a, 0, 35)) << "to a Stop as well";
	EXPECT_EQ(8, Left(&a, 1, 35)) << "but for one not taken";
}
