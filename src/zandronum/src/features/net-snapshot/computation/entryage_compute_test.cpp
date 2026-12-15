// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "entryage_compute.h"
#include <gtest/gtest.h>

#include <vector>

using namespace zx::netsnapshot;

namespace {
// [Kaori-Chani] The ages a track gives over captures of `tics`, one a tic from 100, the first a
// new state's.
std::vector<int> entryagetest_Ages(const std::vector<int>& tics)
{
	SnapEntryTrack t = { 0, 0, 0 };
	std::vector<int> ages;
	for (size_t i = 0; i < tics.size(); ++i)
	{
		ComputeEntryStep(t, i == 0, tics[i], 100 + (int)i);
		ages.push_back(ComputeEntryAge(t, tics[i], 100 + (int)i));
	}
	return ages;
}
}

// [Kaori-Chani] A 4-tic state looping onto itself enters again where its tics rise, as qstate
// alone never changes for it (c44d9).
TEST(SnapshotEntryAge, AFourTicSelfLoopEntersAgainWhereItsTicsRise)
{
	EXPECT_EQ(std::vector<int>({ 0, 1, 2, 3, 0, 1, 2, 3, 0 }),
		entryagetest_Ages({ 4, 3, 2, 1, 4, 3, 2, 1, 4 }));
}

// [Kaori-Chani] A 1-tic state looping onto itself never shows a rise, so its stay less its tics
// left holds it at the tic it entered (c44d9).
TEST(SnapshotEntryAge, AOneTicSelfLoopIsHeldToItsStay)
{
	EXPECT_EQ(std::vector<int>({ 0, 0, 0, 0 }), entryagetest_Ages({ 1, 1, 1, 1 }));
}

// [Kaori-Chani] A random stay enters again on each roll above the tic before it, and a roll equal
// to that, which only a stay that can roll 1 makes, reads at most its last stay less one (c44d9).
TEST(SnapshotEntryAge, ARandomStayEntersAgainOnEachRollAboveTheLastTic)
{
	EXPECT_EQ(std::vector<int>({ 0, 1, 2, 3, 0, 1 }), entryagetest_Ages({ 4, 3, 2, 1, 2, 1 }));
	EXPECT_EQ(std::vector<int>({ 0, 1, 2, 2 }), entryagetest_Ages({ 3, 2, 1, 1 }))
		<< "a roll of 1 after its last tic";
}

// [Kaori-Chani] An A_SetTics raising tics mid-state reads as an entry on that tic, its stay the
// raised one, and one lowering them keeps the entry and its age (c44d9).
TEST(SnapshotEntryAge, AnASetTicsRaisingTicsReadsAsAnEntry)
{
	EXPECT_EQ(std::vector<int>({ 0, 1, 0, 1, 2 }), entryagetest_Ages({ 6, 5, 9, 8, 7 }));
	EXPECT_EQ(std::vector<int>({ 0, 1, 2, 3 }), entryagetest_Ages({ 9, 8, 2, 1 }))
		<< "lowered";
}

// [Kaori-Chani] An endless stay and a frozen actor's keep their entry, a frozen one's age held to
// what its stay ran, and a new state enters whatever its tics (c44d9).
TEST(SnapshotEntryAge, AnEndlessOrFrozenStayKeepsItsEntry)
{
	EXPECT_EQ(std::vector<int>({ 0, 1, 2 }), entryagetest_Ages({ -1, -1, -1 }));
	EXPECT_EQ(std::vector<int>({ 0, 1, 1, 1 }), entryagetest_Ages({ 4, 3, 3, 3 })) << "frozen";
	SnapEntryTrack t = { 0, 0, 0 };
	ComputeEntryStep(t, true, 9, 100);
	ComputeEntryStep(t, true, 2, 103);
	EXPECT_EQ(103, t.entryTic);
	EXPECT_EQ(2, t.stay);
	EXPECT_EQ(0, ComputeEntryAge(t, 2, 103));
	EXPECT_EQ(0, ComputeEntryAge(t, 2, 90)) << "a capture before its entry";
	t.stay = 300;
	EXPECT_EQ(5, ComputeEntryAge(t, 254, 108)) << "a stay past the byte's 254";
	const SnapEntryTrack raised = { 100, 2, 2 };
	EXPECT_EQ(3, ComputeEntryAge(raised, 5, 103)) << "tics past its stay, unheld";
	const SnapEntryTrack ended = { 100, 4, 4 };
	EXPECT_EQ(3, ComputeEntryAge(ended, -1, 103)) << "no tics left to hold by";
}
