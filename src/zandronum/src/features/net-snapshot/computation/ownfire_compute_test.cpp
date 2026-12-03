// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "ownfire_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

static SnapOwnShot ownfiretest_Shot(unsigned int tic, unsigned int ms)
{
	SnapOwnShot s;
	s.tic = tic;
	s.ms = ms;
	s.x = 100;
	s.y = 200;
	return s;
}

static SnapOwnMissile ownfiretest_Missile(unsigned int servedTic, unsigned int ms, unsigned int id)
{
	SnapOwnMissile m;
	m.servedTic = servedTic;
	m.ms = ms;
	m.x = 130;
	m.y = 200;
	m.id = id;
	return m;
}

// [Kaori-Chani] The LAN order the old stamp lost: shot k's missile lands before its arm, and each
// pairs with its own by tic, never with the next shot's, so the wait is 0 and not the interval.
TEST(SnapshotOwnFire, EachShotPairsWithItsOwnMissileByTicWhicheverComesFirst)
{
	SnapOwnFire f;
	ComputeOwnFireReset(f, 96, 1000);
	SnapOwnFireOut out;
	for (unsigned int k = 0; k < 3; ++k)
	{
		const unsigned int tic = 100 + 14 * k, ms = 5000 + 400 * k;
		ComputeOwnFireMissile(f, ownfiretest_Missile(tic, ms, 70 + k), out);
		EXPECT_FALSE(out.paired) << "held for the arm that comes after it";
		ComputeOwnFireTic(f, tic, ms + 5);
		EXPECT_TRUE(ComputeOwnFireArm(f, ownfiretest_Shot(tic, ms + 5), out));
		EXPECT_TRUE(out.paired);
		EXPECT_EQ(0u, out.waitMS) << "met before its tic was predicted, so drawable at once";
		EXPECT_TRUE(out.timed);
		EXPECT_EQ(70 + k, out.id) << "its own missile, shot " << k;
		EXPECT_EQ(0u, out.expired);
	}
	EXPECT_EQ(0u, f.nShots);
	EXPECT_EQ(0u, f.nMissiles);
}

// [Kaori-Chani] With latency the shot is armed first and its missile pairs on arrival, only once
// its payload's server had processed the shot's tic: an earlier missile serves no later shot.
TEST(SnapshotOwnFire, AMissileServesOnlyAShotItsServerHadProcessed)
{
	SnapOwnFire f;
	ComputeOwnFireReset(f, 96, 1000);
	SnapOwnFireOut out;
	ComputeOwnFireTic(f, 200, 1000);
	EXPECT_TRUE(ComputeOwnFireArm(f, ownfiretest_Shot(200, 1000), out));
	EXPECT_FALSE(out.paired);
	ComputeOwnFireMissile(f, ownfiretest_Missile(199, 1060, 5), out);
	EXPECT_FALSE(out.paired) << "the server had not processed tic 200 yet";
	ComputeOwnFireTic(f, 201, 1028);
	ComputeOwnFireMissile(f, ownfiretest_Missile(201, 1130, 6), out);
	EXPECT_TRUE(out.paired);
	EXPECT_EQ(102u, out.waitMS) << "from when tic 201 was predicted";
	EXPECT_EQ(1u, out.windupTics);
	EXPECT_EQ(6u, out.id);

	const SnapOwnShot at = ownfiretest_Shot(300, 2000);
	EXPECT_FALSE(ComputeOwnFireServes(f, at, ownfiretest_Missile(300, 3001, 1))) << "too late";
	SnapOwnMissile far = ownfiretest_Missile(300, 2000, 1);
	far.x = 100 + 97;
	EXPECT_FALSE(ComputeOwnFireServes(f, at, far)) << "past the radius";
	EXPECT_TRUE(ComputeOwnFireServes(f, at, ownfiretest_Missile(300, 1000, 1)))
		<< "the window runs both ways";
	EXPECT_FALSE(ComputeOwnFireServes(f, at, ownfiretest_Missile(300, 999, 1)));
}

// [Kaori-Chani] The double arm settled: a second arm at a tic already held is the same shot, and a
// new shot no longer replaces one still waiting, so neither is counted unmatched for it.
TEST(SnapshotOwnFire, ASecondArmAtAHeldTicIsTheSameShotAndANewShotReplacesNone)
{
	SnapOwnFire f;
	ComputeOwnFireReset(f, 96, 1000);
	SnapOwnFireOut out;
	EXPECT_TRUE(ComputeOwnFireArm(f, ownfiretest_Shot(10, 100), out));
	EXPECT_FALSE(ComputeOwnFireArm(f, ownfiretest_Shot(10, 101), out)) << "the same shot";
	ComputeOwnFireTic(f, 24, 500);
	EXPECT_TRUE(ComputeOwnFireArm(f, ownfiretest_Shot(24, 500), out));
	EXPECT_EQ(2u, f.nShots);
	EXPECT_EQ(0u, out.expired);
	ComputeOwnFireMissile(f, ownfiretest_Missile(24, 560, 9), out);
	EXPECT_TRUE(out.paired);
	EXPECT_EQ(60u, out.waitMS) << "the newest shot it serves, tic 24's, not tic 10's";
	EXPECT_EQ(1u, f.nShots);
	EXPECT_EQ(10u, f.shots[0].tic) << "tic 10's still waits for its own";
}

// [Kaori-Chani] The wait runs from when the client predicted the served tic, so a weapon's wind-up
// is reported beside it as fire to served tics, and a tic whose time isn't held leaves it untimed.
TEST(SnapshotOwnFire, TheWaitRunsFromTheServedTicsPredictedTimeWithTheWindUpBesideIt)
{
	SnapOwnFire f;
	ComputeOwnFireReset(f, 96, 1000);
	SnapOwnFireOut out;
	ComputeOwnFireArm(f, ownfiretest_Shot(100, 1000), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(108, 1300, 1), out);
	EXPECT_TRUE(out.paired);
	EXPECT_FALSE(out.timed) << "no tic's time held yet";
	EXPECT_EQ(0u, out.waitMS);
	EXPECT_EQ(8u, out.windupTics);

	for (unsigned int t = 100; t <= 110; ++t)
		ComputeOwnFireTic(f, t, 1000 + 28 * (t - 100));
	ComputeOwnFireArm(f, ownfiretest_Shot(100, 1000), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(108, 1244, 2), out);
	EXPECT_TRUE(out.timed);
	EXPECT_EQ(20u, out.waitMS) << "from tic 108's 1224, not the shot's 1000";
	EXPECT_EQ(8u, out.windupTics);

	ComputeOwnFireArm(f, ownfiretest_Shot(110, 1280), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(111, 1290, 3), out);
	EXPECT_TRUE(out.timed);
	EXPECT_EQ(0u, out.waitMS) << "met before the client predicted tic 111";

	ComputeOwnFireArm(f, ownfiretest_Shot(99, 1290), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(99, 1300, 4), out);
	EXPECT_TRUE(out.paired);
	EXPECT_FALSE(out.timed) << "tic 99's time was never held";

	for (unsigned int t = 111; t <= 100 + SNAP_OWNFIRE_TICS; ++t)
		ComputeOwnFireTic(f, t, 2000);
	ComputeOwnFireArm(f, ownfiretest_Shot(100, 2000), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(100, 2010, 5), out);
	EXPECT_TRUE(out.paired);
	EXPECT_FALSE(out.timed) << "tic 100's slot has since held a later tic";
}

// [Kaori-Chani] A match in the middle of a ring closes the gap behind it: the held entries after
// the one taken keep their order, on either side.
TEST(SnapshotOwnFire, AMatchInsideARingKeepsTheOthersInOrder)
{
	SnapOwnFire f;
	ComputeOwnFireReset(f, 96, 1000);
	SnapOwnFireOut out;
	ComputeOwnFireArm(f, ownfiretest_Shot(10, 100), out);
	ComputeOwnFireArm(f, ownfiretest_Shot(20, 110), out);
	ComputeOwnFireArm(f, ownfiretest_Shot(30, 120), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(25, 150, 4), out);
	EXPECT_TRUE(out.paired) << "the newest it serves is tic 20's, the middle one";
	ASSERT_EQ(2u, f.nShots);
	EXPECT_EQ(10u, f.shots[0].tic);
	EXPECT_EQ(30u, f.shots[1].tic);

	ComputeOwnFireReset(f, 96, 1000);
	ComputeOwnFireMissile(f, ownfiretest_Missile(5, 200, 1), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(50, 210, 2), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(60, 220, 3), out);
	EXPECT_TRUE(ComputeOwnFireArm(f, ownfiretest_Shot(40, 230), out));
	EXPECT_TRUE(out.paired);
	EXPECT_EQ(2u, out.id) << "the oldest serving tic 40, the middle missile";
	ASSERT_EQ(2u, f.nMissiles);
	EXPECT_EQ(1u, f.missiles[0].id);
	EXPECT_EQ(3u, f.missiles[1].id);
}

// [Kaori-Chani] Unmatched means a shot outlived the window; a missile no shot claimed is dropped
// uncounted, and a full ring gives up its oldest of either.
TEST(SnapshotOwnFire, AShotPastTheWindowIsUnmatchedAndAFullRingGivesUpItsOldest)
{
	SnapOwnFire f;
	ComputeOwnFireReset(f, 96, 1000);
	SnapOwnFireOut out;
	ComputeOwnFireArm(f, ownfiretest_Shot(1, 0), out);
	ComputeOwnFireMissile(f, ownfiretest_Missile(0, 900, 3), out);
	EXPECT_FALSE(out.paired);
	ComputeOwnFireArm(f, ownfiretest_Shot(80, 2500), out);
	EXPECT_EQ(1u, out.expired) << "tic 1's shot outlived the window";
	EXPECT_EQ(1u, f.nShots);
	EXPECT_EQ(0u, f.nMissiles) << "the stray missile dropped, not counted";

	ComputeOwnFireReset(f, 96, 1000);
	unsigned int expired = 0;
	for (unsigned int k = 0; k <= SNAP_OWNFIRE_RING; ++k)
	{
		ComputeOwnFireArm(f, ownfiretest_Shot(k, k), out);
		expired += out.expired;
	}
	EXPECT_EQ(1u, expired);
	EXPECT_EQ((unsigned int)SNAP_OWNFIRE_RING, f.nShots);
	EXPECT_EQ(1u, f.shots[0].tic);
	for (unsigned int k = 0; k <= SNAP_OWNFIRE_RING; ++k)
		ComputeOwnFireMissile(f, ownfiretest_Missile(0, k, k), out);
	EXPECT_EQ((unsigned int)SNAP_OWNFIRE_RING, f.nMissiles);
	EXPECT_EQ(1u, f.missiles[0].id);
}
