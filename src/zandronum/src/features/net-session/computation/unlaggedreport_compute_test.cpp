// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-session/computation/unlaggedreport_compute.h"

#include <gtest/gtest.h>

using namespace zx::netsession;

TEST(ComputeLogShot, NumbersShotsAndKeepsTheMostRecent)
{
	ShotLog log;
	for (int i = 0; i < kShotsKept + 5; i++)
	{
		UnlaggedShot s;
		s.tic = i;
		ComputeLogShot(log, s);
	}
	ASSERT_EQ((size_t)kShotsKept, log.shots.size());
	EXPECT_EQ(6, log.shots.front().number);
	EXPECT_EQ(5, log.shots.front().tic);
	EXPECT_EQ(kShotsKept + 5, log.shots.back().number);
	EXPECT_EQ(kShotsKept + 6, log.next);
}

TEST(ComputeShotJson, TheShotAndEachPlayerWhereTheTraceMetThemAndWhereTheyWere)
{
	UnlaggedShot s;
	s.number = 3;
	s.shooter = 0;
	s.tic = 700;
	s.rewindTic = 696;
	s.drawnTic = 695.25;
	s.hitPlayer = 1;
	s.traced = true;
	s.hitNetId = 57;
	ShotPlayer p;
	p.player = 1;
	p.x = 10; p.y = -20.5; p.z = 0;
	p.presentX = 14; p.presentY = -20.5; p.presentZ = 0;
	p.drawnTic = 692.5;
	s.players.push_back(p);
	p.player = 2;
	p.drawnTic = 695.25;
	s.players.push_back(p);
	EXPECT_EQ("{\"n\":3,\"shooter\":0,\"tic\":700,\"rewind\":696,\"drawn\":695.250,\"hit\":1,\"traced\":1,\"hitNetId\":57,\"players\":["
		"{\"p\":1,\"x\":10.000,\"y\":-20.500,\"z\":0.000,"
		"\"px\":14.000,\"py\":-20.500,\"pz\":0.000,\"drawn\":692.500},"
		"{\"p\":2,\"x\":10.000,\"y\":-20.500,\"z\":0.000,"
		"\"px\":14.000,\"py\":-20.500,\"pz\":0.000,\"drawn\":695.250}"
		"],\"bx\":0.000,\"by\":0.000,\"bz\":0.000,"
		"\"angle\":0.000,\"pitch\":0.000,\"near\":[]}", ComputeShotJson(s));
	// [Kaori-Chani] A client's also says where its last frame showed each one, and when.
	s.players.resize(1);
	s.players[0].shown = true;
	s.players[0].shownX = 9; s.players[0].shownY = -20.5; s.players[0].shownZ = 0;
	s.shownBack = 0.75;
	s.own = true;
	s.ownX = 1; s.ownY = 2.25; s.ownZ = -8;
	s.bodyX = 3; s.bodyY = 4; s.bodyZ = 5;
	const std::string shown = ComputeShotJson(s);
	EXPECT_NE(std::string::npos, shown.find(
		"\"drawn\":692.500,\"sx\":9.000,\"sy\":-20.500,\"sz\":0.000}],\"back\":0.750,"
		"\"ox\":1.000,\"oy\":2.250,\"oz\":-8.000,"
		"\"bx\":3.000,\"by\":4.000,\"bz\":5.000,\"angle\"")) << shown;
}

// [Kaori-Chani] The trace's angle and pitch, and each actor near its line with its id, whether it
// is a mirror, and where this side held it.
TEST(ComputeShotJson, TheTracesAngleAndPitchAndTheActorsNearItsLine)
{
	UnlaggedShot s;
	s.angle = 359.5;
	s.pitch = -2.25;
	ShotNear a;
	a.id = 70;
	a.mirror = true;
	a.x = 1700; a.y = 520.5;
	s.near.push_back(a);
	a.id = 71;
	a.mirror = false;
	a.x = 1772; a.y = 504;
	s.near.push_back(a);
	const std::string json = ComputeShotJson(s);
	EXPECT_NE(std::string::npos, json.find("\"players\":[],\"bx\":0.000,"
		"\"by\":0.000,\"bz\":0.000,\"angle\":359.500,\"pitch\":-2.250,"
		"\"near\":[{\"id\":70,\"m\":1,\"x\":1700.000,\"y\":520.500},"
		"{\"id\":71,\"m\":0,\"x\":1772.000,\"y\":504.000}]}")) << json;
}

// [Kaori-Chani] Near a shot is ahead of it, within its range along its line and kShotNearReach
// across it, at any angle.
TEST(ComputeShotNear, AheadWithinTheRangeAndTheReachAcrossTheLine)
{
	EXPECT_TRUE(ComputeShotNear(128, 512, 0.0, 8192, 1700, 512)) << "on the line";
	EXPECT_TRUE(ComputeShotNear(128, 512, 0.0, 8192, 1700, 512 + kShotNearReach)) << "at the reach";
	EXPECT_FALSE(ComputeShotNear(128, 512, 0.0, 8192, 1700, 512 + kShotNearReach + 1))
		<< "past the reach";
	EXPECT_FALSE(ComputeShotNear(128, 512, 0.0, 8192, 100, 512)) << "behind the shooter";
	EXPECT_FALSE(ComputeShotNear(128, 512, 0.0, 1000, 1700, 512)) << "past the range";
	EXPECT_TRUE(ComputeShotNear(0, 0, 90.0, 8192, -40, 500)) << "north, 40 to the left";
	EXPECT_FALSE(ComputeShotNear(0, 0, 90.0, 8192, 500, 0)) << "north, the east is across";
}

TEST(ComputeNoteTrace, TheLatestShotTakesWhatItsTraceHit)
{
	ShotLog log;
	const double from[3] = { 7, -8.5, 9 };
	ComputeNoteTrace(log, 9, std::vector<ShotNear>(), from);
	EXPECT_TRUE(log.shots.empty());
	ComputeLogShot(log, UnlaggedShot());
	ComputeLogShot(log, UnlaggedShot());
	EXPECT_FALSE(log.shots.back().traced);
	ShotNear a;
	a.id = 70;
	ComputeNoteTrace(log, 41, std::vector<ShotNear>(1, a), from);
	EXPECT_NE(std::string::npos, ComputeShotJson(log.shots.back()).find(
		"\"bz\":0.000,\"tx\":7.000,\"ty\":-8.500,\"tz\":9.000,\"angle\""));
	EXPECT_EQ(std::string::npos, ComputeShotJson(log.shots.front()).find("\"tx\""));
	EXPECT_TRUE(log.shots.back().traced);
	EXPECT_EQ(41, log.shots.back().hitNetId);
	ASSERT_EQ(1u, log.shots.back().near.size());
	EXPECT_EQ(70, log.shots.back().near[0].id);
	EXPECT_TRUE(log.shots.front().near.empty());
	EXPECT_FALSE(log.shots.front().traced);
	EXPECT_EQ(-1, log.shots.front().hitNetId);
	EXPECT_NE(std::string::npos, ComputeShotJson(log.shots.front()).find("\"traced\":0,\"hitNetId\":-1"));
}

TEST(ComputeShotLogJson, TheRoleAndEveryShot)
{
	ShotLog log;
	EXPECT_EQ("{\"role\":\"server\",\"secondMoves\":0,\"shots\":[]}",
		ComputeShotLogJson(log, "server"));
	log.secondMoves = 7;
	ComputeLogShot(log, UnlaggedShot());
	ComputeLogShot(log, UnlaggedShot());
	const std::string json = ComputeShotLogJson(log, "client");
	EXPECT_EQ(0u, json.find("{\"role\":\"client\",\"secondMoves\":7,\"shots\":[{"
		"\"n\":1,"));
	EXPECT_NE(std::string::npos, json.find("]},{\"n\":2,"));
}
