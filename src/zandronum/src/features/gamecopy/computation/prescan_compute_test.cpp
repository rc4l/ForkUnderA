// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/gamecopy/computation/prescan_compute.h"

#include <gtest/gtest.h>

using namespace zx::gamecopy;

namespace {

const PrescanStamp kNow = { true, 41, 3, 7, 900, 1200, 6200, 3100, 12, 530, 75 };

}

TEST(PrescanCompute, AScanFoundForThisFillHolds)
{
	EXPECT_TRUE(ComputePrescanFresh(kNow, kNow, false));
}

// [rc4l] Each way the map can have changed since the tic's end turns the handoff back to the whole scan.
TEST(PrescanCompute, AnyChangeSinceTheScanVoidsIt)
{
	PrescanStamp s = kNow;
	s.found = false;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false)) << "a tic that ran no playsim found nothing";
	s = kNow; s.fill = 40;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false)) << "found for an earlier fill";
	s = kNow; s.level = 2;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false)) << "found on the last level";
	s = kNow; s.effects = 6;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false)) << "a main-thread effect ran since";
	s = kNow; s.sectors = 1199;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false));
	s = kNow; s.sides = 6199;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false));
	s = kNow; s.lines = 3099;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false));
	s = kNow; s.mapWrites = 11;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false)) << "a threaded client's take-back parse wrote the map after the scan";
	s = kNow; s.notes = 74;
	EXPECT_FALSE(ComputePrescanFresh(s, kNow, false)) << "an actor that parse spawned changed a line after the scan, as a SkyCamCompat copying its sky to a wall does";
	EXPECT_FALSE(ComputePrescanFresh(kNow, kNow, true)) << "a client's map changes between tics";
}

// [rc4l] A medal icon spawned after the playsim joins the thinker and sector lists the scan walked, but changes nothing it compared on the map.
TEST(PrescanCompute, AListChangeVoidsTheActorScanAlone)
{
	PrescanStamp s = kNow;
	EXPECT_TRUE(ComputeActorScanFresh(s, kNow, false));
	s.lists = 899;
	EXPECT_FALSE(ComputeActorScanFresh(s, kNow, false));
	EXPECT_TRUE(ComputePrescanFresh(s, kNow, false));
	s = kNow; s.fill = 40;
	EXPECT_FALSE(ComputeActorScanFresh(s, kNow, false));
}

// [Doruk-Aksoy] A threaded client's take-back parse may set an actor's state or move it after the scan pre-took its record, though the map's half still holds.
TEST(PrescanCompute, APacketParsedSinceVoidsTheActorScanAlone)
{
	PrescanStamp s = kNow;
	s.packets = 529;
	EXPECT_FALSE(ComputeActorScanFresh(s, kNow, false));
	EXPECT_TRUE(ComputePrescanFresh(s, kNow, false));
}

TEST(PrescanCompute, TheHandoffTakesEachCandidateOnceInOrder)
{
	std::vector<int> out = { 99 };
	ComputeTakeCandidates({ 40, 3, 17 }, { 17, 5 }, { 3, 2 }, 100, out);
	EXPECT_EQ((std::vector<int>{ 2, 3, 5, 17, 40 }), out);
}

// [rc4l] A blend or seen mark left from a level with more items names none of this one's.
TEST(PrescanCompute, CandidatesOutsideTheMapAreDropped)
{
	std::vector<int> out;
	ComputeTakeCandidates({ 4, -1 }, { 10, 12 }, {}, 10, out);
	EXPECT_EQ((std::vector<int>{ 4 }), out);
	ComputeTakeCandidates({}, {}, {}, 10, out);
	EXPECT_TRUE(out.empty());
}

// [Doruk-Aksoy] A client makes no scan, since none it could make is ever fresh there, and every other role does.
TEST(PrescanCompute, AClientMakesNoScan)
{
	EXPECT_FALSE(ComputePrescanWanted(true));
	EXPECT_TRUE(ComputePrescanWanted(false));
	EXPECT_FALSE(ComputePrescanFresh(kNow, kNow, true));
	EXPECT_FALSE(ComputeActorScanFresh(kNow, kNow, true));
}

// [Doruk-Aksoy] The last fill's actor list is kept until a thinker joins or leaves a list or the level changes, and a fill with none made walks the thinkers.
TEST(PrescanCompute, TheActorListIsKeptWhileNoThinkerJoinsOrLeaves)
{
	ActorListStamp made;
	made.made = true; made.level = 3; made.thinkerLists = 40;
	ActorListStamp now = made;
	EXPECT_TRUE(ComputeActorListKept(made, now));
	now.thinkerLists = 41;
	EXPECT_FALSE(ComputeActorListKept(made, now)) << "a thinker spawned, died or changed its statnum";
	now = made; now.level = 4;
	EXPECT_FALSE(ComputeActorListKept(made, now)) << "a new level's actors";
	EXPECT_FALSE(ComputeActorListKept(ActorListStamp(), now)) << "no list made yet";
}

// [Doruk-Aksoy] A client's fill finds its own sides from the logs, where every other fill has a scan or compares them whole.
TEST(PrescanCompute, OnlyAClientFillListsTheNotedItself)
{
	EXPECT_TRUE(ComputeFillListsNoted(false, true));
	EXPECT_FALSE(ComputeFillListsNoted(true, true)) << "a fresh scan already lists them";
	EXPECT_FALSE(ComputeFillListsNoted(false, false)) << "single player compares whole when no scan holds";
	EXPECT_FALSE(ComputeFillListsNoted(true, false));
}

// [Doruk-Aksoy] The records a tic's end took are swapped in only when taken, its actor list still holds, and the console player's view of them is unchanged.
TEST(PrescanCompute, PreTakenRecordsAreUsedOnlyUnderTheViewTheyWereTakenFor)
{
	int cameraA = 0, cameraB = 0;
	EXPECT_TRUE(ComputePreTakeUsable(true, true, &cameraA, &cameraA, 4, 4));
	EXPECT_FALSE(ComputePreTakeUsable(false, true, &cameraA, &cameraA, 4, 4)) << "none taken this tic";
	EXPECT_FALSE(ComputePreTakeUsable(true, false, &cameraA, &cameraA, 4, 4)) << "a thinker joined or left a list after the tic's end";
	EXPECT_FALSE(ComputePreTakeUsable(true, true, &cameraA, &cameraB, 4, 4)) << "the camera moved to another actor, which visibility and the icon read";
	EXPECT_FALSE(ComputePreTakeUsable(true, true, &cameraA, &cameraA, 4, 5)) << "the chase camera toggled";
}

// [Doruk-Aksoy] A client on the game-thread schedule parses no packet beside its tic, so its tic's end scan of the map holds until the fill unless a take-back parse writes it, and of the actors unless ghost mirrors are posed there.
TEST(PrescanCompute, AClientsScanIsTrustedOnlyWithThreadedTicsAndItsActorsOnlyWithoutGhosts)
{
	EXPECT_FALSE(ComputeMapScanUntrusted(false, false)) << "single player always trusts its scan";
	EXPECT_TRUE(ComputeMapScanUntrusted(true, false)) << "inline client tics read packets between tics";
	EXPECT_FALSE(ComputeMapScanUntrusted(true, true));
	EXPECT_FALSE(ComputeActorScanUntrusted(false, false, true));
	EXPECT_TRUE(ComputeActorScanUntrusted(true, false, false));
	EXPECT_FALSE(ComputeActorScanUntrusted(true, true, false));
	EXPECT_TRUE(ComputeActorScanUntrusted(true, true, true)) << "ghost mirrors are relinked at every fill";
}
