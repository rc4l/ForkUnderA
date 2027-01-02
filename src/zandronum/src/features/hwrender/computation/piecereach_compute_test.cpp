// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

#include "features/hwrender/computation/piecereach_compute.h"

#include <gtest/gtest.h>

#include <utility>

using namespace zx::hwrender;

namespace {

typedef std::vector<std::pair<unsigned, unsigned> > Runs;

Runs RunsOf(PieceReach &reach, std::vector<int> ids, unsigned bridge = 0)
{
	std::vector<DrawRun> runs;
	reach.ComputeRuns(ids.data(), (int)ids.size(), bridge, runs);
	Runs out;
	for (const DrawRun &r : runs) out.push_back({ r.first, r.count });
	return out;
}

Runs Within(std::vector<DrawRun> runs, unsigned first, unsigned count)
{
	std::vector<DrawRun> parts;
	ComputeRunsWithin(runs, first, count, parts);
	Runs out;
	for (const DrawRun &r : parts) out.push_back({ r.first, r.count });
	return out;
}

} // namespace

TEST(PieceReach, OnlyTheReachedPiecesAreSent)
{
	PieceReach reach;
	for (int i = 0; i < 200; i++) reach.Add(i * 6, 6, i);
	EXPECT_EQ(200u, reach.Pieces());
	EXPECT_EQ(Runs({ { 18, 6 }, { 900, 6 } }), RunsOf(reach, { 150, 3 }));
	// [Doruk-Aksoy] A second view starts from nothing marked.
	EXPECT_EQ(Runs({ { 60, 6 } }), RunsOf(reach, { 10 }));
	EXPECT_EQ(Runs(), RunsOf(reach, {}));
}

// [Doruk-Aksoy] More ids than the lists are fetched ahead by.
TEST(PieceReach, AViewOfManyIdsReachesThemAll)
{
	PieceReach reach;
	std::vector<int> ids;
	Runs every;
	for (int i = 0; i < 40; i++)
	{
		reach.Add(i * 12, 6, i);
		ids.push_back(39 - i);
		every.push_back({ (unsigned)i * 12, 6 });
	}
	EXPECT_EQ(every, RunsOf(reach, ids));
}

TEST(PieceReach, NeighboursAndNearOnesJoin)
{
	PieceReach reach;
	for (int i = 0; i < 10; i++) reach.Add(i * 6, 6, i);
	EXPECT_EQ(Runs({ { 12, 12 } }), RunsOf(reach, { 2, 3 }));
	EXPECT_EQ(Runs({ { 0, 6 }, { 18, 6 } }), RunsOf(reach, { 0, 3 }, 11));
	EXPECT_EQ(Runs({ { 0, 24 } }), RunsOf(reach, { 0, 3 }, 12));
}

TEST(PieceReach, AnIdHoldsSeveralPiecesAndRepeatsHarmlessly)
{
	PieceReach reach;
	reach.Add(0, 6, 4);
	reach.Add(6, 3, 5);
	reach.Add(9, 6, 4);
	EXPECT_EQ(Runs({ { 0, 6 }, { 9, 6 } }), RunsOf(reach, { 4, 4 }));
}

TEST(PieceReach, APieceOfNoIdIsAlwaysSent)
{
	PieceReach reach;
	reach.Add(0, 6, 1);
	reach.Add(6, 6, -1);
	EXPECT_EQ(Runs({ { 6, 6 } }), RunsOf(reach, {}));
	EXPECT_EQ(Runs({ { 0, 12 } }), RunsOf(reach, { 1 }));
}

TEST(PieceReach, IdsTheLevelHasNoPieceOfAreIgnored)
{
	PieceReach reach;
	reach.Add(0, 6, 1);
	EXPECT_EQ(Runs(), RunsOf(reach, { -1, 0, 7 }));
}

TEST(PieceReach, APieceMovesToAnotherId)
{
	PieceReach reach;
	for (int i = 0; i < 3; i++) reach.Add(i * 6, 6, 2);
	// [Doruk-Aksoy] From the middle, the head and the tail of its list.
	reach.Move(1, 9);
	EXPECT_EQ(Runs({ { 0, 6 }, { 12, 6 } }), RunsOf(reach, { 2 }));
	EXPECT_EQ(Runs({ { 6, 6 } }), RunsOf(reach, { 9 }));
	reach.Move(2, 9);
	EXPECT_EQ(Runs({ { 0, 6 } }), RunsOf(reach, { 2 }));
	reach.Move(0, -1);
	EXPECT_EQ(Runs({ { 0, 6 } }), RunsOf(reach, { 2 }));
	EXPECT_EQ(Runs({ { 0, 18 } }), RunsOf(reach, { 9 }));
	// [Doruk-Aksoy] To the id it has, to another id below 0, and a piece there is none of: nothing changes.
	reach.Move(1, 9);
	reach.Move(0, -5);
	reach.Move(3, 9);
	EXPECT_EQ(Runs({ { 0, 18 } }), RunsOf(reach, { 9 }));
	reach.Move(0, 2);
	EXPECT_EQ(Runs({ { 0, 6 } }), RunsOf(reach, { 2 }));
	EXPECT_EQ(Runs(), RunsOf(reach, {}));
}

TEST(PieceReach, ANewLevelStartsEmpty)
{
	PieceReach reach;
	reach.Add(0, 6, -1);
	reach.Add(6, 6, 1);
	reach.Clear();
	EXPECT_EQ(0u, reach.Pieces());
	EXPECT_EQ(Runs(), RunsOf(reach, { 1 }));
	reach.Add(0, 3, 1);
	EXPECT_EQ(Runs({ { 0, 3 } }), RunsOf(reach, { 1 }));
}

TEST(ComputeRunsWithin, CutsTheRunsToTheBatch)
{
	const std::vector<DrawRun> runs = { { 0, 10 }, { 20, 10 }, { 40, 10 } };
	EXPECT_EQ(Runs({ { 5, 5 }, { 20, 10 }, { 40, 2 } }), Within(runs, 5, 37));
	EXPECT_EQ(Runs({ { 22, 3 } }), Within(runs, 22, 3));
	EXPECT_EQ(Runs(), Within(runs, 10, 10));
	EXPECT_EQ(Runs(), Within(runs, 60, 5));
	EXPECT_EQ(Runs(), Within({}, 0, 5));
	// [Doruk-Aksoy] No vertices asked for inside a run gives none.
	EXPECT_EQ(Runs(), Within(runs, 25, 0));
}
