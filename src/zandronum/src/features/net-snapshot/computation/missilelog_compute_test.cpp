// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missilelog_compute_test.cpp
//
// Description: fua_missile_report's log: which shot an end belongs to, which missile a
// drawn mirror does, what each keeps and where it stops, and the JSON.
//
//-----------------------------------------------------------------------------

#include <gtest/gtest.h>

#include "features/net-snapshot/computation/missilelog_compute.h"

using namespace zx::netsnapshot;

static SnapMissileAt ml_Place(double tic, double x)
{
	SnapMissileAt p;
	p.tic = tic;
	p.at[0] = x;
	return p;
}

static SnapMissileShot ml_Shot(int id, int tic)
{
	SnapMissileShot s;
	s.id = id;
	s.tic = tic;
	return s;
}

TEST(MissileLog, AnEndIsTheNewestFlyingShotsOfItsId)
{
	SnapMissileLog log;
	EXPECT_TRUE(ComputeMissileFired(log, ml_Shot(70, 10)));
	ComputeMissileEnded(log, 70, 1, ml_Place(12, 5));
	EXPECT_TRUE(ComputeMissileFired(log, ml_Shot(70, 20)));
	EXPECT_TRUE(ComputeMissileFired(log, ml_Shot(71, 21)));
	ComputeMissileEnded(log, 70, -1, ml_Place(25, 9));
	ComputeMissileEnded(log, 70, 2, ml_Place(26, 9));
	EXPECT_EQ(1, log.shots[0].hit) << "the first's end stands";
	EXPECT_TRUE(log.shots[1].ended);
	EXPECT_EQ(-1, log.shots[1].hit) << "and the second's, whose id nothing flies under now";
	EXPECT_EQ(25, log.shots[1].end.tic);
	EXPECT_FALSE(log.shots[2].ended);
}

TEST(MissileLog, KeepsSoManyShotsAndPlaces)
{
	SnapMissileLog log;
	for (unsigned int k = 0; k < SNAP_MISSILES_KEPT; ++k)
		EXPECT_TRUE(ComputeMissileFired(log, ml_Shot((int)k, 0)));
	EXPECT_FALSE(ComputeMissileFired(log, ml_Shot(9, 0)));
	EXPECT_EQ(SNAP_MISSILES_KEPT, log.shots.size());
	for (unsigned int k = 0; k <= SNAP_MISSILE_PLACES; ++k)
		ComputeMissileFlew(log.shots[0], ml_Place(k, k));
	EXPECT_EQ(SNAP_MISSILE_PLACES, log.shots[0].places.size());
	ComputeMissileEnded(log, 1, -1, ml_Place(3, 3));
	ComputeMissileFlew(log.shots[1], ml_Place(4, 4));
	EXPECT_TRUE(log.shots[1].places.empty()) << "one that ended flies no further";
}

static SnapMissileMirror ml_Mirror(int id, unsigned int serial, const void* body = NULL)
{
	SnapMissileMirror m;
	m.id = id;
	m.name = "Shot";
	m.serial = serial;
	m.body = body;
	return m;
}

TEST(MissileLog, AMirrorKeepsAPlaceATic)
{
	SnapMissileLog log;
	const double from[3] = { 1, 2, 3 }, later[3] = { 7, 7, 7 };
	const SnapMissileMirror shot = ml_Mirror(70, 5);
	ComputeMissileDrawn(log, shot, 100, from, ml_Place(90.1, 10), true);
	ComputeMissileDrawn(log, shot, 100, later, ml_Place(90.4, 12), true);
	ComputeMissileDrawn(log, shot, 101, later, ml_Place(91.4, 30), true);
	ASSERT_EQ(1u, log.drawn.size());
	const SnapMissileDrawn& m = log.drawn[0];
	EXPECT_EQ(1, m.from[0]) << "where the first frame set out from";
	ASSERT_EQ(2u, m.places.size());
	EXPECT_EQ(12, m.places[0].at[0]) << "the tic's last frame";
	EXPECT_EQ(100, m.first);
	EXPECT_EQ(101, m.last);
	ComputeMissileDrawn(log, shot, 102, later, ml_Place(92, 40), false);
	ComputeMissileDrawn(log, shot, 103, later, ml_Place(93, 41), false);
	EXPECT_EQ(40, log.drawn[0].firstDead.at[0]) << "the first dead frame's";
	EXPECT_EQ(30, log.drawn[0].lastAlive.at[0]);
	EXPECT_EQ(103, log.drawn[0].last);
}

// [Kaori-Chani] The frame that makes a mirror comes before its serial, which its body stands for
// till then; a client that skips tics, or a mirror some frames, still draws the same one on.
TEST(MissileLog, AMirrorIsTheActorItself)
{
	SnapMissileLog log;
	const double from[3] = { 0, 0, 0 };
	const int bodies[2] = { 0, 0 };
	ComputeMissileDrawn(log, ml_Mirror(70, 0, &bodies[0]), 100, from, ml_Place(90, 10), true);
	ComputeMissileDrawn(log, ml_Mirror(70, 5, &bodies[0]), 101, from, ml_Place(91, 20), true);
	ComputeMissileDrawn(log, ml_Mirror(71, 6, &bodies[1]), 104, from, ml_Place(94, 10), true);
	ComputeMissileDrawn(log, ml_Mirror(70, 5, &bodies[0]), 109, from, ml_Place(99, 60), true);
	ASSERT_EQ(2u, log.drawn.size());
	EXPECT_EQ(3u, log.drawn[0].places.size());
	ComputeMissileDrawn(log, ml_Mirror(70, 0, &bodies[0]), 110, from, ml_Place(100, 70), true);
	ASSERT_EQ(3u, log.drawn.size()) << "remade in the same memory, so with no serial yet";
	EXPECT_EQ(5u, log.drawn[0].mirror.serial);
	ComputeMissileDrawn(log, ml_Mirror(70, 0, &bodies[1]), 110, from, ml_Place(100, 70), true);
	EXPECT_EQ(4u, log.drawn.size());
	for (unsigned int k = 0; k < SNAP_MISSILES_KEPT + 5; ++k)
		ComputeMissileDrawn(log, ml_Mirror(9, 100 + k), 100, from, ml_Place(90, 10), true);
	EXPECT_EQ(SNAP_MISSILES_KEPT, log.drawn.size());
}

// [Kaori-Chani] A frame may draw a mirror past its tic's end, alive or dead.
TEST(MissileLog, KeepsTheFurthestAFrameDrewIt)
{
	SnapMissileLog log;
	const double at[4][3] = { { 10, 0, 0 }, { 70, 0, 0 }, { 40, 0, 0 }, { 90, 5, 0 } };
	const SnapMissileMirror shot = ml_Mirror(70, 5);
	ComputeMissileDrawn(log, shot, 100, at[0], ml_Place(90, 30), true);
	EXPECT_EQ(10, log.drawn[0].furthest.at[0]) << "the first frame's own";
	ComputeMissileDrawn(log, shot, 101, at[1], ml_Place(91, 30), true);
	ComputeMissileDrawn(log, shot, 102, at[2], ml_Place(92, 30), true);
	EXPECT_EQ(70, log.drawn[0].furthest.at[0]);
	EXPECT_EQ(91, log.drawn[0].furthest.tic);
	ComputeMissileDrawn(log, shot, 103, at[3], ml_Place(93, 30), false);
	ComputeMissileDrawn(log, shot, 104, at[2], ml_Place(94, 30), false);
	EXPECT_EQ(90, log.drawn[0].furthest.at[0]) << "and dead, too";
}

TEST(MissileLog, PastItsPlacesOnlyTheLastIsKept)
{
	SnapMissileLog log;
	const double from[3] = { 0, 0, 0 };
	const int tics = (int)SNAP_MISSILE_PLACES + 3;
	for (int k = 0; k < tics; ++k)
	{
		ComputeMissileDrawn(log, ml_Mirror(70, 5), 100 + k, from, ml_Place(k, 10 * k), true);
		ComputeMissileDrawn(log, ml_Mirror(70, 5), 100 + k, from, ml_Place(k, (10 * k) + 1), true);
	}
	const SnapMissileDrawn& m = log.drawn[0];
	ASSERT_EQ(SNAP_MISSILE_PLACES, m.places.size());
	EXPECT_EQ((10 * ((int)SNAP_MISSILE_PLACES - 1)) + 1, m.places.back().at[0]);
	EXPECT_EQ((10 * (tics - 1)) + 1, m.lastAlive.at[0]);
}

TEST(MissileLog, WritesItsParts)
{
	SnapMissileLog log;
	EXPECT_EQ("{\"cut\":0,\"shots\":[]}", ComputeMissileShotsJson(log));
	SnapMissileShot s = ml_Shot(70, 10);
	s.shooter = 0;
	s.command = 400;
	s.name = "Shot";
	s.radius = 8;
	s.vel[0] = 20;
	s.drawn[1] = 6.25;
	s.drawn[2] = 7;
	log.cutShort = 2;
	ComputeMissileFired(log, s);
	ComputeMissileFlew(log.shots[0], ml_Place(11, 20));
	ComputeMissileFired(log, ml_Shot(71, 11));
	ComputeMissileEnded(log, 71, 1, ml_Place(11, 5));
	EXPECT_EQ("{\"cut\":2,\"shots\":[{\"shooter\":0,\"id\":70,\"name\":\"Shot\",\"command\":400,"
		"\"tic\":10,\"radius\":8.00,\"start\":[0.00,0.00,0.00],\"vel\":[20.00,0.00,0.00],"
		"\"drawn\":{\"1\":6.25,\"2\":7.00},\"places\":[[11.00,20.00,0.00,0.00]],\"end\":null,"
		"\"hit\":-1},{\"shooter\":-1,\"id\":71,\"name\":\"\",\"command\":0,\"tic\":11,"
		"\"radius\":0.00,\"start\":[0.00,0.00,0.00],\"vel\":[0.00,0.00,0.00],\"drawn\":{},"
		"\"places\":[],\"end\":[11.00,5.00,0.00,0.00],\"hit\":1}]}", ComputeMissileShotsJson(log));

	std::map<int, std::vector<double> > at;
	at[1] = std::vector<double>(3, 1.5);
	at[2] = std::vector<double>(3, 2.0);
	log.tics.push_back(std::make_pair(10, at));
	log.tics.push_back(std::make_pair(11, std::map<int, std::vector<double> >()));
	EXPECT_EQ("{\"tics\":[[10,{\"1\":[1.50,1.50,1.50],\"2\":[2.00,2.00,2.00]}],[11,{}]]}",
		ComputeMissileTicsJson(log));
	EXPECT_EQ("{\"tics\":[[10,{\"2\":[2.00,2.00,2.00]}],[11,{}]]}", ComputeMissileTicsJson(log, 2));

	SnapMissileCommand c;
	c.tic = 400;
	c.back = 0.5;
	c.shown = at;
	log.commands.push_back(c);
	log.commands.push_back(SnapMissileCommand());
	EXPECT_EQ("{\"commands\":[[400,0.50,{\"1\":[1.50,1.50,1.50],\"2\":[2.00,2.00,2.00]}],"
		"[0,0.00,{}]]}", ComputeMissileCommandsJson(log));

	const double from[3] = { 0, 0, 0 }, further[3] = { 12, 0, 0 };
	ComputeMissileDrawn(log, ml_Mirror(70, 5), 100, from, ml_Place(90, 10), true);
	ComputeMissileDrawn(log, ml_Mirror(70, 5), 100, further, ml_Place(90, 10), true);
	ComputeMissileDrawn(log, ml_Mirror(71, 6), 100, from, ml_Place(90, 11), false);
	EXPECT_EQ("{\"drawn\":[{\"id\":70,\"name\":\"Shot\",\"first\":100,\"last\":100,"
		"\"from\":[0.00,0.00,0.00],\"furthest\":[90.00,12.00,0.00,0.00],"
		"\"places\":[[90.00,10.00,0.00,0.00]],"
		"\"alive\":[90.00,10.00,0.00,0.00],\"dead\":null},{\"id\":71,\"name\":\"Shot\","
		"\"first\":100,\"last\":100,\"from\":[0.00,0.00,0.00],"
		"\"furthest\":[90.00,0.00,0.00,0.00],\"places\":[],\"alive\":null,"
		"\"dead\":[90.00,11.00,0.00,0.00]}]}", ComputeMissileDrawnJson(log));
}
