// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: stand_compute_test.cpp
//
// Description: Whether a player's rounded record stands on a floor, still,
// sloped or moving, what carries them between records, and a lift's rider and
// a ledge's edge drawn through the smoothing.
//
//-----------------------------------------------------------------------------

#include <math.h>
#include <string.h>
#include <gtest/gtest.h>

#include "features/net-snapshot/format.h"
#include "features/net-snapshot/computation/lead_compute.h"
#include "features/net-snapshot/computation/smooth_compute.h"
#include "features/net-snapshot/computation/stand_compute.h"

using namespace zx::netsnapshot;

static fixed_t st_U(double units)
{
	return (fixed_t)(long long)floor(units * 65536.0 + 0.5);
}

static double st_D(fixed_t v)
{
	return (double)v / 65536.0;
}

// [Kaori-Chani] One record at a height over a floor, as ghostactor.cpp takes it.
static double st_Take(SnapStand& s, int tic, double z, double floorZ, bool bLevel = true,
	double tilt = 0.0)
{
	const fixed_t at[3] = { 0, 0, st_U(z) };
	ComputeStandCarry(s, tic, st_U(floorZ));
	ComputeStandLevel(s, bLevel);
	const bool bStands = ComputeStandsOn(s, at[2], st_U(floorZ), tilt);
	return st_D(ComputeStandTake(s, at, tic, tic, bStands, false, st_U(floorZ), 0));
}

static SnapStand st_New()
{
	SnapStand s;
	ComputeStandReset(s);
	return s;
}

TEST(SnapshotStand, ARoundedRecordStandsOnItsFloor)
{
	SnapStand s = st_New();
	EXPECT_EQ(st_Take(s, 1, 9.0, 8.5), 8.5);
	EXPECT_EQ(st_Take(s, 2, 8.0, 8.5), 8.5);
	EXPECT_EQ(st_Take(s, 3, 41.0, 8.5), 41.0);
	EXPECT_EQ(st_Take(s, 4, 7.0, 8.5), 7.0);
	EXPECT_FALSE(s.bStands);
}

TEST(SnapshotStand, OneMovingUpOrDownIsInTheAir)
{
	SnapStand s = st_New();
	EXPECT_EQ(st_Take(s, 1, 9.0, 8.5, false), 9.0);
	EXPECT_FALSE(s.bStands);
	EXPECT_EQ(s.level, 0u);
}

// [Kaori-Chani] On a slope the rounding of x and y moves the floor under the record too.
TEST(SnapshotStand, ASlopeAllowsForItsTilt)
{
	SnapStand s = st_New();
	EXPECT_EQ(st_Take(s, 1, 9.0, 8.25), 9.0);
	EXPECT_EQ(st_Take(s, 2, 10.0, 9.25, true, 0.5), 9.25);
}

// [Kaori-Chani] The first record in the air is still at the ledge's height, and is drawn there.
TEST(SnapshotStand, SteppingOffKeepsTheHeightUntilItChanges)
{
	SnapStand s = st_New();
	EXPECT_EQ(st_Take(s, 1, 41.0, 40.5), 40.5);
	EXPECT_EQ(st_Take(s, 2, 41.0, 8.5, false), 40.5);
	EXPECT_EQ(st_Take(s, 3, 39.0, 8.5, false), 39.0);
	EXPECT_EQ(st_Take(s, 4, 39.0, 8.5, false), 39.0);
	EXPECT_EQ(st_Take(s, 5, 9.0, 8.5), 8.5);
}

TEST(SnapshotStand, AFloorCarriesAStanderAndNoOther)
{
	SnapStand s = st_New();
	EXPECT_EQ(ComputeStandCarry(s, 5, st_U(4.0)), fixed_t(0));
	st_Take(s, 5, 8.0, 8.0);
	EXPECT_EQ(ComputeStandCarry(s, 5, st_U(12.0)), fixed_t(0));
	EXPECT_EQ(st_D(ComputeStandCarry(s, 6, st_U(12.0))), 4.0);
	EXPECT_EQ(st_D(s.z), 12.0);
	// [Kaori-Chani] Three tics in one frame rise a third each, which the next is drawn by.
	EXPECT_EQ(st_D(ComputeStandCarry(s, 9, st_U(18.0))), 6.0);
	EXPECT_EQ(st_D(s.rise[0]), 2.0);
	EXPECT_EQ(st_D(s.rise[2]), 2.0);
	EXPECT_EQ(st_D(s.rise[3]), 4.0);
	EXPECT_EQ(st_D(ComputeStandLag(s, st_U(0.25))), 1.5);
	EXPECT_EQ(st_D(ComputeStandCarry(s, 30, st_U(18.0))), 0.0);
	EXPECT_EQ(st_D(s.rise[3]), 0.0);
	st_Take(s, 31, 60.0, 18.0, false);
	EXPECT_EQ(ComputeStandCarry(s, 32, st_U(20.0)), fixed_t(0));
	EXPECT_EQ(st_D(s.z), 60.0);
	EXPECT_EQ(ComputeStandLag(s, 0), fixed_t(0));
	SnapStand none = st_New();
	EXPECT_EQ(ComputeStandLag(none, 0), fixed_t(0));
}

// [Kaori-Chani] A floor that drops 9 units a tic or more leaves its stander in the air.
TEST(SnapshotStand, AFastDropLetsGo)
{
	SnapStand s = st_New();
	st_Take(s, 1, 100.0, 100.0);
	st_Take(s, 2, 100.0, 100.0);
	EXPECT_EQ(st_D(ComputeStandCarry(s, 3, st_U(92.0))), -8.0);
	EXPECT_EQ(st_D(s.z), 92.0);
	EXPECT_EQ(ComputeStandCarry(s, 4, st_U(60.0)), fixed_t(0));
	EXPECT_EQ(st_D(s.z), 92.0);
	EXPECT_FALSE(s.bStands);
	EXPECT_EQ(st_Take(s, 5, 92.0, 60.0), 92.0);
}

TEST(SnapshotStand, ARecordIsKnownByItsTicAndPlace)
{
	SnapStand s = st_New();
	const fixed_t at[3] = { st_U(1.0), st_U(2.0), st_U(3.0) };
	EXPECT_FALSE(ComputeStandKnown(s, at, 0));
	ComputeStandTake(s, at, 7, 1, true, false, st_U(3.0), st_U(1.0));
	EXPECT_TRUE(ComputeStandKnown(s, at, 7));
	EXPECT_FALSE(ComputeStandKnown(s, at, 8));
	for (int a = 0; a < 3; ++a)
	{
		fixed_t off[3] = { at[0], at[1], at[2] };
		off[a] = st_U(9.0);
		EXPECT_FALSE(ComputeStandKnown(s, off, 7));
	}
}

// [Kaori-Chani] A client's lift is ahead of the record, or a little behind a late first one, and a
// jump's top, level for one record, isn't taken for it.
TEST(SnapshotStand, AMovingFloorIsMetWhereItWas)
{
	for (const double way : { 4.0, -4.0 })
	{
		SnapStand s = st_New();
		st_Take(s, 1, 200.0, 200.0);
		st_Take(s, 2, 200.0, 200.0);
		for (int tic = 3; tic < 9; ++tic)
		{
			const double was = (tic > 4) ? 200.0 + way * (tic - 4) : 200.0;
			EXPECT_EQ(st_Take(s, tic, was, 200.0 + way * (tic - 2)), 200.0 + way * (tic - 2))
				<< way << " at " << tic;
		}
		EXPECT_EQ(st_Take(s, 9, 200.0 + way * 9.0, 200.0 + way * 7.0), 200.0 + way * 7.0);
		EXPECT_EQ(st_Take(s, 10, 200.0 + way * 3.0, 200.0 + way * 8.0), 200.0 + way * 3.0);
		EXPECT_EQ(st_Take(s, 11, 200.0 + way * 12.0, 200.0 + way * 9.0), 200.0 + way * 12.0);
		st_Take(s, 12, 200.0 + way * 10.0, 200.0 + way * 10.0, false);
		EXPECT_EQ(st_Take(s, 13, 200.0 + way * 12.0, 200.0 + way * 11.0), 200.0 + way * 12.0);
	}
}

TEST(SnapshotStand, AThingsTopAboveTheFloorIsStoodOn)
{
	SnapStand s = st_New();
	const fixed_t z = st_U(9.0), floorZ = st_U(8.5);
	EXPECT_TRUE(ComputeStandsOnTop(s, z, floorZ, st_U(9.0)));
	EXPECT_FALSE(ComputeStandsOnTop(s, z, floorZ, st_U(8.5)));
	EXPECT_FALSE(ComputeStandsOnTop(s, z, floorZ, st_U(10.5)));
	EXPECT_FALSE(ComputeStandsOnTop(s, st_U(12.0), floorZ, st_U(9.0)));
	s.rise[0] = st_U(-2.0);
	EXPECT_TRUE(ComputeStandsOnTop(s, z, floorZ, st_U(10.5)));
	s.rise[0] = st_U(2.0);
	EXPECT_TRUE(ComputeStandsOnTop(s, z, floorZ, st_U(10.5)));
}

// [Kaori-Chani] A bridge's top that rounds as the floor beside it does is still drawn on, not at
// the floor's height kept, and a height kept while level is never past the rounding.
TEST(SnapshotStand, AThingsTopKeepsNoFloorsHeight)
{
	SnapStand s = st_New();
	const fixed_t at[3] = { 0, 0, st_U(9.0) };
	EXPECT_EQ(st_Take(s, 1, 9.0, 8.5), 8.5);
	ComputeStandLevel(s, true);
	EXPECT_EQ(st_D(ComputeStandTake(s, at, 2, 2, false, true, st_U(8.5), 0)), 9.0);
	EXPECT_EQ(st_Take(s, 3, 9.0, 8.5), 8.5);
	EXPECT_EQ(st_Take(s, 4, 9.0, -32.0), 8.5);
	s.z = st_U(13.0);
	EXPECT_EQ(st_Take(s, 5, 9.0, -32.0), 9.0);
	s.z = st_U(13.0);
	EXPECT_EQ(st_Take(s, 6, 9.0, -32.0, false), 13.0);
}

TEST(SnapshotStand, AServersStanderIsRewoundToTheirFloor)
{
	const fixed_t z = st_U(8.5), wire = st_U(9.0), other = st_U(8.0);
	EXPECT_EQ(ComputeStandPast(z, z, true, false, wire, 0.0), z);
	EXPECT_EQ(ComputeStandPast(z, z, false, false, wire, 0.0), wire);
	EXPECT_EQ(ComputeStandPast(z, z, true, true, wire, 0.0), wire);
	EXPECT_EQ(ComputeStandPast(z, other, true, false, wire, 0.0), wire);
	const fixed_t far = st_U(9.5);
	EXPECT_EQ(ComputeStandPast(z, z, true, false, far, 0.0), far) << "no client would tell";
	EXPECT_EQ(ComputeStandPast(z, z, true, false, far, 1.0), z);
}

TEST(SnapshotStand, OneWhoHangsIsTurnedOverAndBack)
{
	EXPECT_EQ(st_D(ComputeStandTurn(st_U(40.0), 0)), 40.0);
	EXPECT_EQ(st_D(ComputeStandTurn(st_U(144.5), st_U(56.0))), -200.5);
	EXPECT_EQ(st_D(ComputeStandTurn(st_U(-200.5), st_U(56.0))), 144.5);
}

// [Kaori-Chani] Their ceiling is a floor at minus its height, which carries them the other way.
TEST(SnapshotStand, ACeilingCarriesOneWhoHangs)
{
	SnapStand s = st_New();
	s.hang = st_U(56.0);
	EXPECT_EQ(st_Take(s, 1, -200.0, -200.5), -200.5);
	EXPECT_EQ(st_Take(s, 2, -200.0, -200.5), -200.5);
	EXPECT_EQ(st_D(ComputeStandCarry(s, 3, st_U(-204.5))), 4.0) << "up with a rising one";
	EXPECT_EQ(st_D(s.z), -204.5);
	EXPECT_EQ(st_D(ComputeStandLag(s, st_U(0.25))), 3.0) << "and below its place till then";
	EXPECT_EQ(ComputeStandCarry(s, 4, st_U(-214.5)), fixed_t(0)) << "but not with a fast one";
	EXPECT_FALSE(s.bStands);
}

// [Kaori-Chani] Whatever the ceiling's height and the crouch, both sides must come to one height
// from a record, with a class that crouches lower than the wire tells too.
TEST(SnapshotStand, BothSidesHangAPlayerFromTheSamePlace)
{
	const double full = 56.0;
	unsigned int hung = 0, reads = 0;
	for (double ceiling = 200.0; ceiling < 202.0; ceiling += 0.0625)
	{
		for (int factor = 65536 / 4; factor <= 65536; factor += 1024)
		{
			const WORD misc = (WORD)(QuantCrouch(factor, 65536) << SNAPMISC_CROUCH_SHIFT);
			const fixed_t hang = ComputeLeadHeight(st_U(full), misc);
			const double height = full * factor / 65536.0;
			const fixed_t wire = ComputeStandTurn(st_U(floor(ceiling - height + 0.5)), hang);
			const double loose = ComputeLeadLoose(hang, misc);
			const fixed_t server = ComputeStandPast(st_U(-ceiling), st_U(-ceiling), true, false,
				wire, loose);
			SnapStand s = st_New();
			ComputeStandLevel(s, true);
			const bool bStands = ComputeStandsOn(s, wire, st_U(-ceiling), loose);
			ASSERT_EQ(server, bStands ? st_U(-ceiling) : wire) << ceiling << " by " << factor;
			// [Kaori-Chani] A crouch the wire tells as none has no room for what that is off by.
			const bool bTold = (factor == 65536) || ((misc & SNAPMISC_CROUCH_MASK) != 0);
			if (bTold && (factor >= 65536 / 2))
				ASSERT_TRUE(bStands) << ceiling << " by " << factor;
			hung += bStands ? 1 : 0;
			++reads;
		}
	}
	EXPECT_LT(hung, reads) << "none crouched past the wire's";
}

// [Kaori-Chani] A server's player and a client's drawing of them, a tic at a time: the records come
// `late` tics after, each bunch at once, and the client's floor runs a tic ahead of the newest.
struct StandClient
{
	SnapStand		s;
	SnapSmooth		chain;
	SnapSmoothCfg	cfg;
	SnapSmoothStats	stats;
	fixed_t			target;
	int				record;

	StandClient() : target(0), record(-1)
	{
		ComputeStandReset(s);
		memset(&chain, 0, sizeof(chain));
		memset(&stats, 0, sizeof(stats));
		cfg.stepLimit = 32;
		cfg.extrapLimit = 1;
		cfg.missileLimit = 0;
		cfg.bStepPop = true;
		cfg.bInReset = false;
		cfg.ticRate = 35;
	}
	fixed_t Fold(SnapSmooth& on, unsigned int ms)
	{
		SnapSmoothIn in;
		memset(&in, 0, sizeof(in));
		in.z = target;
		in.posGapTics = 1;
		in.serverTic = record;
		in.kind = SNAP_SMOOTH_BODY;
		fixed_t x, y, z;
		ComputeSmooth(on, in, cfg, ms, stats, x, y, z);
		return z;
	}
	void Carry(int tic, double floorZ)
	{
		const fixed_t carried = ComputeStandCarry(s, tic, st_U(floorZ));
		chain.tz = chain.tz + carried;
		if (s.bHave)
			target = s.z;
	}
	void Record(int tic, int serverTic, double z, bool bLevel, double floorZ, unsigned int ms)
	{
		const fixed_t at[3] = { 0, 0, st_U(floor(z + 0.5)) };
		Carry(tic, floorZ);
		ComputeStandLevel(s, bLevel);
		target = ComputeStandTake(s, at, serverTic, tic,
			ComputeStandsOn(s, at[2], st_U(floorZ), 0.0), false, st_U(floorZ), 0);
		record = serverTic;
		Fold(chain, ms);
	}
	// [Kaori-Chani] The end of a tic, drawn from a copy as a frame's is.
	double Drawn(int tic, double floorZ, unsigned int ms)
	{
		Carry(tic, floorZ);
		SnapSmooth copy = chain;
		return st_D(Fold(copy, ms));
	}
};

TEST(SnapshotStand, ALiftsRiderIsDrawnOnItAtEveryTic)
{
	// [Kaori-Chani] The tics each record comes late, on a clean link and a jittered one.
	const int clean[4] = { 0, 0, 0, 0 }, jittered[4] = { 0, 2, 1, 0 };
	for (const double speed : { 0.375, 4.0, -1.5, -8.0 })
		for (const int* late : { clean, jittered })
		{
			StandClient c;
			const auto lift = [speed](int tic) { return (tic < 10) ? 500.0
				: 500.0 + speed * (tic - 9); };
			int next = 0;
			for (int tic = 1; tic < 60; ++tic)
			{
				const unsigned int ms = (unsigned int)(tic * 1000 / 35);
				// [Kaori-Chani] A client's tic: its packets, then its movers, then its frame.
				for (; next + late[next % 4] < tic; ++next)
					c.Record(tic - 1, next, lift(next), true, lift(tic - 1), ms + 3);
				const double floorZ = lift(tic);
				EXPECT_NEAR(c.Drawn(tic, floorZ, ms + 28), floorZ, 0.001)
					<< speed << " late " << late[1] << " at " << tic;
			}
		}
}

// [Kaori-Chani] Off a ledge between two whole units, down a fall and onto a floor between two more,
// no step goes up and none is over a unit off the server's.
TEST(SnapshotStand, OffALedgeAndDownNothingPops)
{
	StandClient c;
	double z = 40.5, vel = 0.0, last = 40.5;
	for (int tic = 1; tic < 40; ++tic)
	{
		const unsigned int ms = (unsigned int)(tic * 1000 / 35);
		const double floorZ = (tic < 10) ? 40.5 : 8.5;
		z += vel;
		if (z <= floorZ)
		{
			z = floorZ;
			vel = 0.0;
		}
		else
			vel -= (vel == 0.0) ? 2.0 : 1.0;
		c.Record(tic - 1, tic, z, vel == 0.0, floorZ, ms);
		const double drawn = c.Drawn(tic, floorZ, ms + 28);
		EXPECT_LE(drawn, last + 0.001) << tic;
		if (z == floorZ)
			EXPECT_NEAR(drawn, z, 0.6) << tic;
		last = drawn;
	}
	EXPECT_EQ(last, 8.5);
}
