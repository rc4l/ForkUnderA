// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "entryage_compute.h"
#include "anim_compute.h"	// [Kaori-Chani] ComputeMsSpawnReplay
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

// [Kaori-Chani] A 2-tic loop under a 3-tic catch-up, entered on 610 and 614 and captured on 612
// and 615, is dated where SetState entered it, where the track dates its first sight (c44d10).
TEST(SnapshotEntryAge, ANotedEntryIsDatedWhereSetStateMadeIt)
{
	SnapEntryTrack t = { 0, 0, 0 };
	ComputeEntryStep(t, true, 1, 612);
	EXPECT_EQ(1, ComputeStampedAge(true, 610, t, 1, 612));
	EXPECT_EQ(0, ComputeStampedAge(false, 610, t, 1, 612)) << "the track, a tic late";
	ComputeEntryStep(t, false, 2, 615);
	EXPECT_EQ(0, ComputeStampedAge(true, 614, t, 2, 615));
	EXPECT_EQ(0, ComputeNotedAge(615, 615)) << "a note on the capture's own tic";
}

// [Kaori-Chani] A death entered on 547 and first captured on 552 is dated 547, where the track
// would give it no age at all (c44d10).
TEST(SnapshotEntryAge, ADeathSeenLateIsDatedAtItsEntry)
{
	SnapEntryTrack t = { 0, 0, 0 };
	ComputeEntryStep(t, true, 4, 552);
	EXPECT_EQ(4, ComputeStampedAge(true, 547, t, 4, 552));
	EXPECT_EQ(0, ComputeStampedAge(false, 547, t, 4, 552));
}

// [Kaori-Chani] An A_SetTics raising tics mid-state notes nothing, so the entry stays where
// SetState made it, though the track reads the rise as an entry (c44d10).
TEST(SnapshotEntryAge, AnASetTicsMidStateLeavesTheNotedEntry)
{
	SnapEntryTrack t = { 0, 0, 0 };
	ComputeEntryStep(t, true, 4, 601);
	ComputeEntryStep(t, false, 8, 603);
	EXPECT_EQ(5, ComputeStampedAge(true, 600, t, 5, 606));
	EXPECT_EQ(ComputeEntryAge(t, 5, 606), ComputeStampedAge(false, 600, t, 5, 606))
		<< "a stale note falls back to the track";
}

// [Kaori-Chani] A note since the last capture is a re-entry whatever the tics show, and a spawn's
// note dates the spawn on the tic it ran, its first tick's (c44d14).
TEST(SnapshotEntryAge, ANoteSinceTheLastCaptureIsAReEntry)
{
	EXPECT_TRUE(ComputeNotedSince(true, 613, 612));
	EXPECT_TRUE(ComputeNotedSince(true, 612, 612)) << "the tic after the capture ran";
	EXPECT_FALSE(ComputeNotedSince(true, 611, 612));
	EXPECT_FALSE(ComputeNotedSince(false, 613, 612));
	EXPECT_EQ(350, ComputeNotedSpawnTic(true, 350, 358));
	EXPECT_EQ(358, ComputeNotedSpawnTic(false, 350, 358));
}

// [Kaori-Chani] A clock told A at tic 0 is told A again after a hold it lost whole, entered on 54;
// the same entry sent again, or one at rest, held or at its age's cap, is no new one.
TEST(SnapshotEntryAge, AStateToldAgainIsANewEntryOnlyWhereItsDateSaysSo)
{
	EXPECT_TRUE(ComputeStateToldAgain(true, 0, 54, false, false, false));
	EXPECT_FALSE(ComputeStateToldAgain(false, 0, 54, false, false, false)) << "another state";
	EXPECT_FALSE(ComputeStateToldAgain(true, 54, 54, false, false, false)) << "sent again";
	EXPECT_FALSE(ComputeStateToldAgain(true, 53, 54, false, false, false)) << "dated a tic off";
	EXPECT_FALSE(ComputeStateToldAgain(true, 54, 0, false, false, false)) << "an older one";
	EXPECT_FALSE(ComputeStateToldAgain(true, 0, 54, true, false, false)) << "at rest";
	EXPECT_FALSE(ComputeStateToldAgain(true, 0, 54, false, true, false)) << "held";
	EXPECT_FALSE(ComputeStateToldAgain(true, 0, 54, false, false, true)) << "its age at the cap";
}

// [Kaori-Chani] 4bc44d11's id 100, its Death entered on 641 and left for state 3 by the capture on
// 647: age 5, sent as 6; none on the head itself, alive, unnoted or past a second, 1 on its tic.
// [MGOOOOOO] A spawn no note saw has the tic -1, which no head has.
TEST(SnapshotEntryAge, AHeadIsToldForTheDyingAndForAStateGivenAtTheSpawn)
{
	EXPECT_TRUE(ComputeTellsHead(true, 641, 600));
	EXPECT_TRUE(ComputeTellsHead(false, 641, 641));
	EXPECT_FALSE(ComputeTellsHead(false, 642, 641));
	EXPECT_FALSE(ComputeTellsHead(false, 0, -1));
}

TEST(SnapshotEntryAge, ADyingActorsHeadIsSentOnlyOnceLeft)
{
	EXPECT_EQ(6, ComputeHeadAge(true, true, false, 641, 647));
	EXPECT_EQ(0, ComputeHeadAge(true, true, true, 641, 647)) << "on the head, APPEAR's own age";
	EXPECT_EQ(0, ComputeHeadAge(false, true, false, 641, 647)) << "alive";
	EXPECT_EQ(0, ComputeHeadAge(true, false, false, 641, 647)) << "no branch noted";
	EXPECT_EQ(SNAP_HEAD_HORIZON + 1,
		ComputeHeadAge(true, true, false, 641, 642 + SNAP_HEAD_HORIZON));
	EXPECT_EQ(0, ComputeHeadAge(true, true, false, 641, 643 + SNAP_HEAD_HORIZON)) << "past it";
	EXPECT_EQ(1, ComputeHeadAge(true, true, false, 641, 642)) << "left on its tic";
}

// [Kaori-Chani] An enter read a tic after its own, with no spawn age: one spawned on its tic is a
// tic old by then and replays it, and one whose state was entered before is past any replay, where
// it ran a tic of an old actor's spawn frame and left a frame of one tic for the next.
TEST(SnapshotEntryAge, AnEnterWithNoSpawnAgeAndAnOlderStateIsAnOldActors)
{
	const int enter = 500, newest = 501, horizon = 35;
	const int fresh = newest - ComputeEnterSpawnTic(enter, 0, 0, horizon);
	EXPECT_EQ(1, fresh);
	EXPECT_EQ(1, ComputeMsSpawnReplay(true, fresh, 0));
	for (int age : { 1, 127 })
	{
		const int old = newest - ComputeEnterSpawnTic(enter, 0, age, horizon);
		EXPECT_LT(horizon, old);
		EXPECT_EQ(0, ComputeMsSpawnReplay(true, old, 0));
	}
	EXPECT_EQ(8, newest - ComputeEnterSpawnTic(enter, 7, 3, horizon)) << "one told";
}
