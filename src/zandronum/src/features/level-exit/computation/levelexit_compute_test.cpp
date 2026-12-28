// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-exit/computation/levelexit_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <string>

#include "features/sector-damage/computation/sectordamage_compute.h"

using namespace zx::levelexit;

namespace {

Exit SampleExit()
{
	Exit exit;
	exit.kind = KIND_MAP;
	exit.source = BY_LINE;
	exit.position = 3;
	exit.flags = 0x105;
	exit.skill = 2;
	exit.line = 70000;
	exit.player = 4;
	exit.announce = true;
	exit.map = "MAP29";
	return exit;
}

} // namespace

TEST(LevelExit, ExitSpecialsAndTheirNeighbours)
{
	for (const int special : { 74, 75, 243, 244 })
		EXPECT_TRUE(ComputeIsExitSpecial(special)) << special;
	for (const int special : { 0, 73, 76, 80, 242, 245, 243 + 256 })
		EXPECT_FALSE(ComputeIsExitSpecial(special)) << special;
}

TEST(LevelExit, ChangeLevelWithoutANameEndsTheGame)
{
	EXPECT_EQ(ComputeChangeLevelKind("MAP02"), KIND_MAP);
	EXPECT_EQ(ComputeChangeLevelKind(""), KIND_ENDGAME);
	EXPECT_EQ(ComputeChangeLevelKind(nullptr), KIND_ENDGAME);
}

TEST(LevelExit, TheEventRunsOnlyInAPlainMoment)
{
	Moment on;
	on.enabled = true;
	for (const Kind kind : { KIND_NORMAL, KIND_SECRET, KIND_MAP, KIND_ENDGAME })
		EXPECT_EQ(ComputeRoute(on, kind), ROUTE_EVENT);

	EXPECT_EQ(ComputeRoute(Moment(), KIND_NORMAL), ROUTE_COMMIT);
	for (bool Moment::*busy : { &Moment::ending, &Moment::unloading, &Moment::deciding, &Moment::committing })
	{
		Moment now = on;
		now.*busy = true;
		EXPECT_EQ(ComputeRoute(now, KIND_NORMAL), ROUTE_COMMIT);
	}
	Moment title = on;
	title.inLevel = false;
	EXPECT_EQ(ComputeRoute(title, KIND_NORMAL), ROUTE_COMMIT);
}

TEST(LevelExit, AClientWaitsForTheServerOnlyWithTheKeyOn)
{
	Moment now;
	now.client = true;
	EXPECT_EQ(ComputeRoute(now, KIND_NORMAL), ROUTE_COMMIT);
	now.enabled = true;
	EXPECT_EQ(ComputeRoute(now, KIND_NORMAL), ROUTE_SERVER);
	now.ending = true;
	EXPECT_EQ(ComputeRoute(now, KIND_NORMAL), ROUTE_SERVER);
}

TEST(LevelExit, SurvivalsCountdownStopsNormalAndSecretExits)
{
	Moment now;
	now.enabled = now.countdown = true;
	EXPECT_EQ(ComputeRoute(now, KIND_NORMAL), ROUTE_NOTHING);
	EXPECT_EQ(ComputeRoute(now, KIND_SECRET), ROUTE_NOTHING);
	EXPECT_EQ(ComputeRoute(now, KIND_MAP), ROUTE_EVENT);
	EXPECT_EQ(ComputeRoute(now, KIND_ENDGAME), ROUTE_EVENT);
	EXPECT_FALSE(ComputeCanResume(now, true, KIND_NORMAL));
	EXPECT_FALSE(ComputeCanResume(now, true, KIND_SECRET));
	EXPECT_TRUE(ComputeCanResume(now, true, KIND_MAP));
}

TEST(LevelExit, ResumingNeedsAHeldExitAndAPlainMoment)
{
	EXPECT_TRUE(ComputeCanResume(Moment(), true, KIND_NORMAL));
	EXPECT_FALSE(ComputeCanResume(Moment(), false, KIND_NORMAL));
	for (bool Moment::*busy : { &Moment::client, &Moment::ending, &Moment::unloading, &Moment::deciding, &Moment::committing })
	{
		Moment now;
		now.*busy = true;
		EXPECT_FALSE(ComputeCanResume(now, true, KIND_NORMAL));
	}
	Moment title;
	title.inLevel = false;
	EXPECT_FALSE(ComputeCanResume(title, true, KIND_NORMAL));
}

TEST(LevelExit, AnyResultButHoldAndDenyAllows)
{
	EXPECT_EQ(ComputeAnswer(0), ANSWER_HOLD);
	EXPECT_EQ(ComputeAnswer(-1), ANSWER_DENY);
	for (const long result : { 1L, 2L, -2L, 1000L })
		EXPECT_EQ(ComputeAnswer(result), ANSWER_ALLOW) << result;
}

TEST(LevelExit, OnlyAHeldExitMakesAOneTimeLineRepeat)
{
	EXPECT_FALSE(ComputeLineRepeats(false, ANSWER_ALLOW));
	EXPECT_TRUE(ComputeLineRepeats(false, ANSWER_HOLD));
	EXPECT_FALSE(ComputeLineRepeats(false, ANSWER_DENY));
	for (const Answer answer : { ANSWER_ALLOW, ANSWER_HOLD, ANSWER_DENY })
		EXPECT_TRUE(ComputeLineRepeats(true, answer));
}

TEST(LevelExit, TheMessageNeedsEveryCondition)
{
	Exit exit = SampleExit();
	EXPECT_TRUE(ComputeAnnounces(exit, false, false, true));
	EXPECT_FALSE(ComputeAnnounces(exit, true, false, true));
	EXPECT_FALSE(ComputeAnnounces(exit, false, true, true));
	EXPECT_FALSE(ComputeAnnounces(exit, false, false, false));
	exit.announce = false;
	EXPECT_FALSE(ComputeAnnounces(exit, false, false, true));
}

TEST(LevelExit, InfoReadsTheExitBeingDecidedThenTheHeldOne)
{
	const Exit held = SampleExit();
	Exit deciding;
	deciding.kind = KIND_SECRET;
	deciding.source = BY_BOSS;

	const int none[] = { 0, -1, -1, 0, 0, -1, -1, -1 };
	const int ofHeld[] = { 1, KIND_MAP, BY_LINE, 3, 0x105, 2, 70000, 4 };
	const int ofDeciding[] = { 0, KIND_SECRET, BY_BOSS, 0, 0, -1, -1, -1 };
	for (int prop = PROP_HELD; prop <= PROP_PLAYER; prop++)
	{
		EXPECT_EQ(ComputeInfo(prop, nullptr, nullptr), none[prop]) << prop;
		EXPECT_EQ(ComputeInfo(prop, nullptr, &held), ofHeld[prop]) << prop;
		EXPECT_EQ(ComputeInfo(prop, &deciding, nullptr), ofDeciding[prop]) << prop;
		EXPECT_EQ(ComputeInfo(prop, &deciding, &held), prop == PROP_HELD ? 1 : ofDeciding[prop]) << prop;
	}
	EXPECT_EQ(ComputeInfo(PROP_PLAYER + 1, &deciding, &held), 0);
	EXPECT_EQ(ComputeInfo(-1, &deciding, &held), 0);
}

TEST(LevelExit, FloorsEndTheLevelAsTheyAlwaysDid)
{
	using namespace zx::sectordamage;
	FloorExit floor = ComputeFloorExit(kExitNormal, 0, false);
	EXPECT_TRUE(floor.exits && floor.killPlayers && !floor.hurts);
	EXPECT_EQ(floor.kind, KIND_NORMAL);
	floor = ComputeFloorExit(kExitSecret, 0, false);
	EXPECT_TRUE(floor.exits && floor.killPlayers && !floor.hurts);
	EXPECT_EQ(floor.kind, KIND_SECRET);
	floor = ComputeFloorExit(kEndGodMode | kEndLevel, 20, false);
	EXPECT_TRUE(!floor.exits && !floor.killPlayers && floor.hurts);
	floor = ComputeFloorExit(kHazard, 5, false);
	EXPECT_TRUE(!floor.exits && floor.hurts);
}

TEST(LevelExit, PlainFloorExitsHurtNobody)
{
	using namespace zx::sectordamage;
	FloorExit floor = ComputeFloorExit(kExitNormal, 0, true);
	EXPECT_TRUE(floor.exits && !floor.killPlayers && !floor.hurts);
	EXPECT_EQ(floor.kind, KIND_NORMAL);
	floor = ComputeFloorExit(kExitSecret, 0, true);
	EXPECT_TRUE(floor.exits && !floor.killPlayers && !floor.hurts);
	EXPECT_EQ(floor.kind, KIND_SECRET);
	const SectorDamage end = ComputeSpecialDamage(kEnd, false);
	floor = ComputeFloorExit(end.flags, end.amount, true);
	EXPECT_TRUE(floor.exits && !floor.killPlayers && !floor.hurts);
	EXPECT_EQ(floor.kind, KIND_NORMAL);
	EXPECT_FALSE(ComputeFloorExit(kEndLevel, 0, true).exits);
	const SectorDamage nukage = ComputeSpecialDamage(kNukage, false);
	floor = ComputeFloorExit(nukage.flags, nukage.amount, true);
	EXPECT_TRUE(!floor.exits && floor.hurts);
}

TEST(LevelExit, TheSavedRecordReadsBack)
{
	const Exit saved = SampleExit();
	Exit read;
	ASSERT_TRUE(ComputeReadRecord(ComputeSaveRecord(saved), 64, read));
	EXPECT_EQ(read.kind, saved.kind);
	EXPECT_EQ(read.source, saved.source);
	EXPECT_EQ(read.position, saved.position);
	EXPECT_EQ(read.flags, saved.flags);
	EXPECT_EQ(read.skill, saved.skill);
	EXPECT_EQ(read.line, saved.line);
	EXPECT_EQ(read.player, saved.player);
	EXPECT_TRUE(read.announce);
	EXPECT_FALSE(read.killPlayers);
	EXPECT_EQ(read.map, saved.map);

	Exit death;
	death.source = BY_SECTOR;
	death.killPlayers = true;
	ASSERT_TRUE(ComputeReadRecord(ComputeSaveRecord(death), 64, read));
	EXPECT_EQ(read.kind, KIND_NORMAL);
	EXPECT_EQ(read.skill, -1);
	EXPECT_EQ(read.player, -1);
	EXPECT_FALSE(read.announce);
	EXPECT_TRUE(read.killPlayers);
	EXPECT_EQ(read.map, "");
}

TEST(LevelExit, ADamagedRecordIsRefused)
{
	const std::string good = ComputeSaveRecord(SampleExit());
	Exit read;
	read.position = 99;
	for (size_t length = 0; length < good.size(); length++)
		EXPECT_FALSE(ComputeReadRecord(good.substr(0, length), 64, read)) << length;
	EXPECT_FALSE(ComputeReadRecord(good + "X", 64, read));

	std::string version = good;
	version[0] = 2;
	EXPECT_FALSE(ComputeReadRecord(version, 64, read));
	EXPECT_FALSE(ComputeReadRecord(good, 4, read));	// player 4 of a game of 4

	for (const size_t field : { 2, 6 })	// [Doruk-Aksoy] The kind and the source, made -1 in the bytes since their enums cannot hold it.
		EXPECT_FALSE(ComputeReadRecord(std::string(good).replace(field, 4, 4, '\xff'), 64, read)) << field;

	const auto refuses = [&read](void (*spoil)(Exit &)) {
		Exit exit = SampleExit();
		spoil(exit);
		return !ComputeReadRecord(ComputeSaveRecord(exit), 64, read);
	};
	EXPECT_TRUE(refuses([](Exit &e) { e.kind = NUM_KINDS; }));
	EXPECT_TRUE(refuses([](Exit &e) { e.source = NUM_SOURCES; }));
	EXPECT_TRUE(refuses([](Exit &e) { e.player = -2; }));
	EXPECT_TRUE(refuses([](Exit &e) { e.map = ""; }));
	EXPECT_TRUE(refuses([](Exit &e) { e.kind = KIND_NORMAL; }));	// a name on an exit that takes none
	EXPECT_EQ(read.position, 99);
}
