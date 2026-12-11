// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-intercept/computation/acsintercept_compute.h"

#include <climits>
#include <cmath>
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

namespace zx { namespace acsintercept { namespace {

double Len(const Vec3 &v)
{
	return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

Vec3 V(double x, double y, double z)
{
	Vec3 v = { x, y, z };
	return v;
}

// [Doruk-Aksoy] A shooter at the map origin facing east, at a still target 256 east standing at height 0 and 56 tall.
InterceptIn Base()
{
	InterceptIn in;
	in.shooter = V(0, 0, 0);
	in.angle = 0;
	in.target = V(256, 0, 0);
	in.targetVel = V(0, 0, 0);
	in.targetHeight = 56;
	in.targetNoGravity = false;
	in.speed = 16;
	in.flags = 0;
	in.offset = V(0, 0, 0);
	in.hasZaim = true;
	in.zaim = 0;
	in.angoff = 0;
	in.spawnOffset = V(0, 0, 0);
	in.time = 0;
	return in;
}

// [Doruk-Aksoy] Where the shot, from the solve origin, and the target's aim point are at the time aimed for.
void ExpectMeets(const InterceptIn &in, const InterceptOut &out, double tol)
{
	const Vec3 o = ComputeInterceptOffset(in.shooter, in.angle, in.offset);
	const double aimZ = in.target.z + (in.hasZaim ? in.zaim : in.targetHeight / 2);
	const bool zvel = in.targetNoGravity || (in.flags & kTargetZVel);
	const double t = out.time;
	EXPECT_NEAR(o.x + out.vel.x * t, in.target.x + in.targetVel.x * t, tol);
	EXPECT_NEAR(o.y + out.vel.y * t, in.target.y + in.targetVel.y * t, tol);
	EXPECT_NEAR(o.z + out.vel.z * t, aimZ + (zvel ? in.targetVel.z * t : 0.0), tol);
}

TEST(AcsInterceptOffset, SideIsRightForwardIsAlongTheAngleUpIsZ)
{
	const Vec3 east = ComputeInterceptOffset(V(10, 20, 30), 0.0, V(8, 16, 4));
	EXPECT_NEAR(east.x, 26, 1e-9);
	EXPECT_NEAR(east.y, 12, 1e-9);  // [Doruk-Aksoy] right of east is south
	EXPECT_NEAR(east.z, 34, 1e-9);
	const Vec3 north = ComputeInterceptOffset(V(0, 0, 0), 0.25, V(8, 16, 0));
	EXPECT_NEAR(north.x, 8, 1e-9);  // [Doruk-Aksoy] right of north is east
	EXPECT_NEAR(north.y, 16, 1e-9);
}

TEST(AcsInterceptSolve, TargetOnTheOriginIsTimeZero)
{
	double t = -1;
	EXPECT_TRUE(ComputeInterceptSolve(V(0, 0, 0), V(5, 0, 0), 10, t));
	EXPECT_EQ(t, 0.0);
}

TEST(AcsInterceptSolve, StillTargetIsDistanceOverSpeed)
{
	double t = 0;
	EXPECT_TRUE(ComputeInterceptSolve(V(300, 400, 0), V(0, 0, 0), 25, t));
	EXPECT_NEAR(t, 20, 1e-12);
}

TEST(AcsInterceptSolve, TargetAsFastAsTheShotComingInIsLinear)
{
	double t = 0;
	EXPECT_TRUE(ComputeInterceptSolve(V(100, 0, 0), V(-10, 0, 0), 10, t));
	EXPECT_NEAR(t, 5, 1e-12);
}

TEST(AcsInterceptSolve, TargetAsFastAsTheShotGoingAwayTakesTheClosestTime)
{
	double t = 0;
	EXPECT_FALSE(ComputeInterceptSolve(V(100, 0, 0), V(10, 0, 0), 10, t));
	EXPECT_EQ(t, kMaxClosestTime);
}

TEST(AcsInterceptSolve, FasterTargetComingInTakesTheEarlierRoot)
{
	// [Doruk-Aksoy] 300 t^2 - 4000 t + 10000 has roots 10/3 and 10.
	double t = 0;
	EXPECT_TRUE(ComputeInterceptSolve(V(100, 0, 0), V(-20, 0, 0), 10, t));
	EXPECT_NEAR(t, 100.0 / 30.0, 1e-12);
}

TEST(AcsInterceptSolve, FasterTargetPassingByTakesTheTimeOfLeastNeededSpeed)
{
	// [Doruk-Aksoy] Crossing at 20 a tic, 100 off the line, a 10-speed shot cannot reach; least needed speed is at 1/t = -(d.v)/(d.d).
	double t = 0;
	EXPECT_FALSE(ComputeInterceptSolve(V(-100, 100, 0), V(20, 0, 0), 10, t));
	EXPECT_NEAR(t, 1.0 / (2000.0 / 20000.0), 1e-12);
}

TEST(AcsInterceptSolve, FasterTargetGoingAwayHasBothRootsNegative)
{
	double t = 0;
	EXPECT_FALSE(ComputeInterceptSolve(V(100, 0, 0), V(20, 0, 0), 10, t));
	EXPECT_EQ(t, kMaxClosestTime);
}

TEST(AcsInterceptSolve, FastCrossingTargetFarAwayIsHeldToTheCap)
{
	double t = 0;
	EXPECT_FALSE(ComputeInterceptSolve(V(1000, 1000, 0), V(-20, 15, 0), 10, t));
	EXPECT_EQ(t, kMaxClosestTime);
}

TEST(AcsInterceptSolve, SlowerTargetComingInTakesTheSecondRoot)
{
	double t = 0;
	EXPECT_TRUE(ComputeInterceptSolve(V(100, 0, 0), V(-5, 0, 0), 10, t));
	EXPECT_NEAR(t, 100.0 / 15.0, 1e-12);
}

TEST(AcsInterceptSolve, GrazingTargetIsOneDoubleRoot)
{
	// [Doruk-Aksoy] Sideways at exactly the shot's speed: the discriminant is 0 and both roots are 20.
	double t = 0;
	EXPECT_TRUE(ComputeInterceptSolve(V(100, 0, 0), V(-5, 10, 0), 10, t));
	EXPECT_EQ(t, 20.0);
}

TEST(AcsInterceptSolve, SlowerTargetTakesThePositiveRoot)
{
	// [Doruk-Aksoy] One root positive and one negative: the shot always catches a slower target.
	double t = 0;
	EXPECT_TRUE(ComputeInterceptSolve(V(100, 0, 0), V(5, 0, 0), 10, t));
	EXPECT_NEAR(t, 20, 1e-12);
}

TEST(AcsInterceptSolve, ZeroSpeedNeverReaches)
{
	double t = 0;
	EXPECT_FALSE(ComputeInterceptSolve(V(100, 0, 0), V(0, 0, 0), 0, t));
	EXPECT_EQ(t, kMaxClosestTime);
}

TEST(AcsInterceptSolve, FirstMeetingIsTheEarliestOverManyShots)
{
	// [Doruk-Aksoy] A fixed generator, so every run judges the same shots.
	uint32_t s = 12345;
	int reached = 0;
	for (int i = 0; i < 2000; ++i)
	{
		double r[7];
		for (int k = 0; k < 7; ++k)
		{
			s = s * 1664525u + 1013904223u;
			r[k] = double(s >> 8) / double(1 << 24) * 2.0 - 1.0;
		}
		const Vec3 d = V(r[0] * 2000, r[1] * 2000, r[2] * 300);
		const Vec3 v = V(r[3] * 30, r[4] * 30, r[5] * 10);
		const double speed = 5 + (r[6] + 1) * 20;
		double t = 0;
		if (!ComputeInterceptSolve(d, v, speed, t)) continue;
		++reached;
		const Vec3 p = V(d.x + v.x * t, d.y + v.y * t, d.z + v.z * t);
		EXPECT_NEAR(Len(p), speed * t, 1e-6 * (1 + speed * t));
		for (int k = 1; k < 200; ++k)
		{
			const double u = t * k / 200.0;
			const Vec3 q = V(d.x + v.x * u, d.y + v.y * u, d.z + v.z * u);
			EXPECT_GT(Len(q) - speed * u, -1e-6 * (1 + speed * u));
		}
	}
	EXPECT_GT(reached, 1000);
}

TEST(AcsIntercept, StillTargetArrivesAtSpeed)
{
	const InterceptOut out = ComputeIntercept(Base());
	EXPECT_TRUE(out.reached);
	EXPECT_NEAR(out.time, 16, 1e-12);
	EXPECT_NEAR(out.vel.x, 16, 1e-12);
	EXPECT_NEAR(out.vel.y, 0, 1e-12);
	EXPECT_NEAR(out.vel.z, 0, 1e-12);
	EXPECT_NEAR(out.leadAngle, 0, 1e-12);
	EXPECT_NEAR(out.angle, 0, 1e-12);
}

TEST(AcsIntercept, MovingTargetIsMetFromTheOffsetOrigin)
{
	InterceptIn in = Base();
	in.shooter = V(-50, 30, 10);
	in.angle = 0.1;
	in.target = V(600, 300, 40);
	in.targetVel = V(-3, 7, 0);
	in.offset = V(12, 20, 32);
	in.speed = 20;
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_TRUE(out.reached);
	EXPECT_NEAR(Len(out.vel), 20, 1e-9);
	ExpectMeets(in, out, 1e-7);
	EXPECT_NEAR(out.angle, out.leadAngle, 1e-15);
}

TEST(AcsIntercept, TargetDueNorthLeadsAQuarterTurn)
{
	InterceptIn in = Base();
	in.target = V(0, 256, 0);
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_NEAR(out.leadAngle, 0.25, 1e-15);
	EXPECT_NEAR(out.vel.y, 16, 1e-12);
}

TEST(AcsIntercept, ZaimDefaultsToHalfTheHeight)
{
	InterceptIn in = Base();
	in.hasZaim = false;
	in.target = V(0, 0, 0);
	in.shooter = V(-100, 0, 0);
	const InterceptOut out = ComputeIntercept(in);
	ExpectMeets(in, out, 1e-9);
	EXPECT_GT(out.vel.z, 0.0);
}

TEST(AcsIntercept, FallingTargetsVerticalSpeedIsLeftOut)
{
	InterceptIn in = Base();
	in.targetVel = V(0, 0, -8);
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_NEAR(out.vel.z, 0, 1e-12);
	EXPECT_NEAR(out.time, 16, 1e-12);
}

TEST(AcsIntercept, FlyingTargetsVerticalSpeedCounts)
{
	InterceptIn in = Base();
	in.targetVel = V(0, 0, 4);
	in.targetNoGravity = true;
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_GT(out.vel.z, 0.0);
	EXPECT_NEAR(Len(out.vel), 16, 1e-9);
	ExpectMeets(in, out, 1e-9);
}

TEST(AcsIntercept, TargetZVelFlagCountsAFallingTargetsVerticalSpeed)
{
	InterceptIn in = Base();
	in.targetVel = V(0, 0, -4);
	in.flags = kTargetZVel;
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_LT(out.vel.z, 0.0);
	ExpectMeets(in, out, 1e-9);
}

TEST(AcsIntercept, FlatSolveLeavesTheHeightOutOfTheTime)
{
	InterceptIn in = Base();
	in.zaim = 192;
	const InterceptOut flat = ComputeIntercept([&] { InterceptIn f = in; f.flags = kFlatSolve; return f; }());
	const InterceptOut full = ComputeIntercept(in);
	EXPECT_NEAR(flat.time, 16, 1e-12);
	EXPECT_NEAR(full.time, 20, 1e-12);  // [Doruk-Aksoy] 256 across, 192 up: 320 at 16 a tic
	EXPECT_NEAR(flat.vel.z, 12, 1e-12); // [Doruk-Aksoy] arriving at 16 tics, faster than the speed
}

TEST(AcsIntercept, GivenTimeSkipsTheSolveAndArrivesThen)
{
	InterceptIn in = Base();
	in.targetVel = V(0, 4, 0);
	in.time = 32;
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_TRUE(out.reached);
	EXPECT_EQ(out.time, 32);
	ExpectMeets(in, out, 1e-9);
}

TEST(AcsIntercept, FixedSpeedFliesAtTheSpeedWithHeightOverTime)
{
	InterceptIn in = Base();
	in.flags = kFixedSpeed;
	in.zaim = 64;
	in.time = 32;
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_NEAR(out.vel.z, 2, 1e-12);
	EXPECT_NEAR(Len(out.vel), 16, 1e-12);
	EXPECT_NEAR(out.vel.y, 0, 1e-12);
}

TEST(AcsIntercept, FixedSpeedHoldsASteepShotToTheSpeed)
{
	InterceptIn in = Base();
	in.flags = kFixedSpeed;
	in.time = 1;
	in.zaim = 100;
	EXPECT_NEAR(ComputeIntercept(in).vel.z, 16, 1e-12);
	in.zaim = -100;
	const InterceptOut down = ComputeIntercept(in);
	EXPECT_NEAR(down.vel.z, -16, 1e-12);
	EXPECT_NEAR(down.vel.x, 0, 1e-12);
}

TEST(AcsIntercept, FixedSpeedOnTheOriginFliesLevelAlongTheShootersAngle)
{
	InterceptIn in = Base();
	in.flags = kFixedSpeed;
	in.angle = 0.25;
	in.target = V(0, 0, 0);
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_EQ(out.time, 0.0);
	EXPECT_NEAR(out.leadAngle, 0.25, 1e-15);
	EXPECT_NEAR(out.vel.y, 16, 1e-12);
	EXPECT_NEAR(out.vel.z, 0, 1e-12);
}

TEST(AcsIntercept, TargetOnTheOriginFliesAlongTheShootersAngle)
{
	InterceptIn in = Base();
	in.angle = 0.5;
	in.target = V(0, 0, 0);
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_NEAR(out.vel.x, -16, 1e-12);
	EXPECT_NEAR(out.vel.y, 0, 1e-12);
	EXPECT_NEAR(out.vel.z, 0, 1e-12);
}

TEST(AcsIntercept, NegativeSpeedIsNoSpeed)
{
	InterceptIn in = Base();
	in.flags = kFixedSpeed;
	in.speed = -5;
	in.time = 10;
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_EQ(Len(out.vel), 0.0);
}

TEST(AcsIntercept, UnreachableTargetTakesTheClosestTime)
{
	InterceptIn in = Base();
	in.targetVel = V(30, 0, 0);
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_FALSE(out.reached);
	EXPECT_EQ(out.time, kMaxClosestTime);
}

TEST(AcsIntercept, AngoffTurnsTheVelocityAndTheProjectileButNotTheLead)
{
	InterceptIn in = Base();
	in.angoff = 0.25;
	const InterceptOut out = ComputeIntercept(in);
	EXPECT_NEAR(out.leadAngle, 0, 1e-12);
	EXPECT_NEAR(out.angle, 0.25, 1e-12);
	EXPECT_NEAR(out.vel.x, 0, 1e-12);
	EXPECT_NEAR(out.vel.y, 16, 1e-12);
}

TEST(AcsIntercept, SpawnMovesFromTheSolveOriginWithoutChangingTheVelocity)
{
	InterceptIn in = Base();
	in.offset = V(0, 0, 32);
	in.spawnOffset = V(10, 4, -8);
	const InterceptOut moved = ComputeIntercept(in);
	in.spawnOffset = V(0, 0, 0);
	const InterceptOut still = ComputeIntercept(in);
	EXPECT_NEAR(moved.spawn.x, 4, 1e-12);
	EXPECT_NEAR(moved.spawn.y, -10, 1e-12);
	EXPECT_NEAR(moved.spawn.z, 24, 1e-12);
	EXPECT_EQ(moved.vel.x, still.vel.x);
	EXPECT_EQ(moved.vel.z, still.vel.z);
	EXPECT_NEAR(still.spawn.z, 32, 1e-12);
}

TEST(AcsInterceptArgs, TimeTakesItsOwnOrderAndZaimOnlyWhenGiven)
{
	const int full[8] = { 1, 2, 300, 4, 5, 6, 7, 0 };
	const ShotArgs a = ComputeInterceptArgs(full, 8, false);
	EXPECT_EQ(a.speed, 300);
	EXPECT_EQ(a.flags, 4);
	EXPECT_EQ(a.side, 5);
	EXPECT_EQ(a.forward, 6);
	EXPECT_EQ(a.up, 7);
	EXPECT_TRUE(a.hasZaim);  // [Doruk-Aksoy] a given zaim of 0 aims at the feet
	EXPECT_EQ(a.zaim, 0);
	EXPECT_EQ(a.angoff, 0);
	EXPECT_EQ(a.time, 0);
	const ShotArgs least = ComputeInterceptArgs(full, 3, false);
	EXPECT_EQ(least.speed, 300);
	EXPECT_EQ(least.flags, 0);
	EXPECT_EQ(least.up, 0);
	EXPECT_FALSE(least.hasZaim);
}

TEST(AcsInterceptArgs, SpawnTakesTheTypeBeforeTheSpeed)
{
	const int full[15] = { 1, 2, 3, 400, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
	const ShotArgs a = ComputeInterceptArgs(full, 15, true);
	EXPECT_EQ(a.speed, 400);
	EXPECT_EQ(a.flags, 5);
	EXPECT_EQ(a.side, 6);
	EXPECT_EQ(a.forward, 7);
	EXPECT_EQ(a.up, 8);
	EXPECT_EQ(a.angoff, 9);
	EXPECT_EQ(a.spawnSide, 10);
	EXPECT_EQ(a.spawnForward, 11);
	EXPECT_EQ(a.spawnUp, 12);
	EXPECT_EQ(a.time, 13);
	EXPECT_EQ(a.newtid, 14);
	EXPECT_TRUE(a.hasZaim);
	EXPECT_EQ(a.zaim, 15);
	const ShotArgs least = ComputeInterceptArgs(full, 4, true);
	EXPECT_EQ(least.speed, 400);
	EXPECT_EQ(least.flags, 0);
	EXPECT_EQ(least.newtid, 0);
	EXPECT_FALSE(least.hasZaim);
}

TEST(AcsInterceptRaw, RoundsAndHolds)
{
	EXPECT_EQ(ComputeInterceptRaw(1.5), INT64_C(98304));
	EXPECT_EQ(ComputeInterceptRaw(-1.0 / 131072), INT64_C(-1));  // [Doruk-Aksoy] half a raw step rounds away from zero
	EXPECT_EQ(ComputeInterceptRaw(std::numeric_limits<double>::quiet_NaN()), INT64_C(0));
	EXPECT_EQ(ComputeInterceptRaw(1e300), INT64_C(4611686018427387904));
	EXPECT_EQ(ComputeInterceptRaw(-1e300), -INT64_C(4611686018427387904));
}

TEST(AcsInterceptRaw, TimeRoundsAndHoldsToAnInt)
{
	EXPECT_EQ(ComputeInterceptTimeRaw(16.25), 1064960);
	EXPECT_EQ(ComputeInterceptTimeRaw(std::numeric_limits<double>::quiet_NaN()), 0);
	EXPECT_EQ(ComputeInterceptTimeRaw(1e12), INT_MAX);
	EXPECT_EQ(ComputeInterceptTimeRaw(-1e12), INT_MIN);
}

TEST(AcsInterceptRaw, TurnsAsADoomAngle)
{
	EXPECT_EQ(ComputeInterceptAngle(0.25), 0x40000000u);
	EXPECT_EQ(ComputeInterceptAngle(-0.25), 0xC0000000u);
	EXPECT_EQ(ComputeInterceptAngle(1.75), 0xC0000000u);
	EXPECT_EQ(ComputeInterceptAngle(1.0 - 1e-12), 0u);  // [Doruk-Aksoy] a full turn wraps to 0
	EXPECT_EQ(ComputeInterceptAngle(std::numeric_limits<double>::quiet_NaN()), 0u);
	EXPECT_EQ(ComputeInterceptAngle(std::numeric_limits<double>::infinity()), 0u);
}

}}} // namespace zx::acsintercept::(anonymous)
