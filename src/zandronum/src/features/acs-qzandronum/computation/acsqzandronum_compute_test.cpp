#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>

#include "features/acs-qzandronum/computation/acsqzandronum_compute.h"

using namespace zx::acsqz;

namespace {

InterceptOut Aim(double ax, double ay, double az, double vx, double vy, double vz, double speed, bool gravity = false, double multiplier = 1.0)
{
	const InterceptIn in = { ax, ay, az, vx, vy, vz, speed, gravity, multiplier };
	return ComputeVelIntercept(in);
}

void ExpectDirect(const InterceptOut &out, double ax, double ay)
{
	EXPECT_FALSE(out.lead);
	EXPECT_DOUBLE_EQ(out.dx, ax);
	EXPECT_DOUBLE_EQ(out.dy, ay);
}

void ExpectLead(const InterceptOut &out, double dx, double dy)
{
	EXPECT_TRUE(out.lead);
	EXPECT_NEAR(out.dx, dx, 1e-9);
	EXPECT_NEAR(out.dy, dy, 1e-9);
}

} // namespace

// [Doruk-Aksoy] The floor counts up to the threshold above it, inclusive; above that another actor is footing, else the air.
TEST(AcsQZandronum, SolidFooting)
{
	EXPECT_EQ(ComputeSolidFooting(0, 0, 0, false), kFootingSolidGround);
	EXPECT_EQ(ComputeSolidFooting(-5, 0, 0, true), kFootingSolidGround);
	EXPECT_EQ(ComputeSolidFooting(10, 0, 10, true), kFootingSolidGround);
	EXPECT_EQ(ComputeSolidFooting(11, 0, 10, true), kFootingSolidActors);
	EXPECT_EQ(ComputeSolidFooting(11, 0, 10, false), kFootingInAir);
	EXPECT_EQ(ComputeSolidFooting(int64_t(1) << 40, int64_t(1) << 39, 0, false), kFootingInAir);
}

// [Doruk-Aksoy] A rewind reports how far back it went; none reports 0.
TEST(AcsQZandronum, UnlaggedRewind)
{
	EXPECT_EQ(ComputeUnlaggedRewind(true, 1000, 993), 7);
	EXPECT_EQ(ComputeUnlaggedRewind(true, 1000, 1000), 0);
	EXPECT_EQ(ComputeUnlaggedRewind(false, 1000, 993), 0);
}

// [Doruk-Aksoy] Only a server rewinds, and never over a rewind a script or a weapon already holds, which would end the game.
TEST(AcsQZandronum, MayReconcile)
{
	EXPECT_TRUE(ComputeMayReconcile(true, false, false));
	EXPECT_FALSE(ComputeMayReconcile(false, false, false));
	EXPECT_FALSE(ComputeMayReconcile(true, true, false));
	EXPECT_FALSE(ComputeMayReconcile(true, false, true));
}

// [Doruk-Aksoy] A run puts back a rewind taken in it or in a run it started, never one an outer run took.
TEST(AcsQZandronum, ReleaseOnRunEnd)
{
	EXPECT_FALSE(ComputeReleaseOnRunEnd(false, 1, 1));
	EXPECT_TRUE(ComputeReleaseOnRunEnd(true, 1, 1));
	EXPECT_TRUE(ComputeReleaseOnRunEnd(true, 2, 1));
	EXPECT_FALSE(ComputeReleaseOnRunEnd(true, 1, 2));
}

// [Doruk-Aksoy] One Random2 draw spreads the lead from 1.0 to 1.2 times the target's speed.
TEST(AcsQZandronum, InterceptMultiplier)
{
	EXPECT_DOUBLE_EQ(ComputeInterceptMultiplier(-255), 1.0);
	EXPECT_DOUBLE_EQ(ComputeInterceptMultiplier(0), 1.1);
	EXPECT_DOUBLE_EQ(ComputeInterceptMultiplier(255), 1.2);
}

// [Doruk-Aksoy] Directions turn counter-clockwise from east, a quarter turn per 0x40000000.
TEST(AcsQZandronum, DirectionAngle)
{
	EXPECT_EQ(ComputeDirectionAngle(1, 0), 0u);
	EXPECT_EQ(ComputeDirectionAngle(0, 5), 0x40000000u);
	EXPECT_EQ(ComputeDirectionAngle(-3, 0), 0x80000000u);
	EXPECT_EQ(ComputeDirectionAngle(0, -2), 0xC0000000u);
	EXPECT_EQ(ComputeDirectionAngle(1, 1), 0x20000000u);
	EXPECT_EQ(ComputeDirectionAngle(0, 0), 0u);
}

// [Doruk-Aksoy] No speed, a target at rest, or one at the shooter's own spot is aimed at directly.
TEST(AcsQZandronum, InterceptAimsDirectly)
{
	ExpectDirect(Aim(100, 20, 0, 0, 10, 0, 0), 100, 20);
	ExpectDirect(Aim(100, 20, 0, 0, 10, 0, -4), 100, 20);
	ExpectDirect(Aim(100, 20, 0, 0, 0, 0, 20), 100, 20);
	ExpectDirect(Aim(0, 0, 0, 0, 10, 0, 20), 0, 0);
}

// [Doruk-Aksoy] A falling target's vertical speed is not led, so one that only falls is aimed at directly.
TEST(AcsQZandronum, InterceptIgnoresFalling)
{
	ExpectDirect(Aim(100, 0, 0, 0, 0, -12, 20, true), 100, 0);
	ExpectLead(Aim(100, 0, 0, 0, 10, 7, 20, true), 100 * std::sqrt(3.0) / 2, 50);
}

// [Doruk-Aksoy] A target crossing the line of fire is led by the law of sines: half the shot's speed is 30 degrees.
TEST(AcsQZandronum, InterceptLeadsCrossing)
{
	const InterceptOut out = Aim(100, 0, 0, 0, 10, 0, 20);
	ExpectLead(out, 100 * std::sqrt(3.0) / 2, 50);
	// [Doruk-Aksoy] The shot along that heading meets the target where it will be.
	const double t = 100 / (20 * out.dx / std::hypot(out.dx, out.dy));
	EXPECT_NEAR(20 * out.dy / std::hypot(out.dx, out.dy) * t, 10 * t, 1e-9);
	ExpectLead(Aim(100, 0, 0, 0, -10, 0, 20), 100 * std::sqrt(3.0) / 2, -50);
	ExpectLead(Aim(100, 0, 0, 0, 10, 0, 20, false, 1.2), 80, 60);
}

// [Doruk-Aksoy] A target faster than the shot is led a quarter turn at most.
TEST(AcsQZandronum, InterceptClampsTooFast)
{
	ExpectLead(Aim(100, 0, 0, 0, 10, 0, 5), 0, 100);
}

// [Doruk-Aksoy] A target moving along the line of fire leaves no axis to turn about, so it is aimed at directly where Q-Zandronum aims at NaN.
TEST(AcsQZandronum, InterceptAlongLineOfFire)
{
	ExpectDirect(Aim(100, 0, 0, 5, 0, 0, 20), 100, 0);
	ExpectDirect(Aim(100, 0, 0, -5, 0, 0, 20, true), 100, 0);
}

// [Doruk-Aksoy] Without gravity a rising target tilts the aim upward, which leaves its horizontal direction alone.
TEST(AcsQZandronum, InterceptRisingKeepsHeading)
{
	ExpectLead(Aim(100, 0, 0, 0, 0, 10, 20), 100 * std::sqrt(3.0) / 2, 0);
}

// [Doruk-Aksoy] Each role answers its own NETSTATE_ number.
TEST(AcsQZandronum, NetworkState)
{
	EXPECT_EQ(kNetStateServer, ComputeNetworkState(true, false, false));
	EXPECT_EQ(kNetStateClient, ComputeNetworkState(false, true, false));
	EXPECT_EQ(kNetStateLocalMultiplayer, ComputeNetworkState(false, false, true));
	EXPECT_EQ(kNetStateSingle, ComputeNetworkState(false, false, false));
}
