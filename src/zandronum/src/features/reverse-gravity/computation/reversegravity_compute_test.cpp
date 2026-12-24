// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Tests for reverse gravity's rules: the upright case is the engine's own arithmetic, and the reversed case its mirror.
#include "gtest/gtest.h"
#include "features/reverse-gravity/computation/reversegravity_compute.h"

namespace
{
using namespace zx::reversegravity;

// [MGOOOOOO] One map unit in fixed point.
const int64_t U = 65536;

// [MGOOOOOO] A room 0 to 128 high, mirrored about 64: a box at z, h tall, sits at 128 - z - h on the other side.
const int64_t kFloor = 0, kCeiling = 128 * U;
int64_t Mirror(int64_t z, int64_t h) { return kFloor + kCeiling - z - h; }

// [MGOOOOOO] Only a Doom-movement player's own body that is not spectating is reversed, and only with the flag.
TEST(ComputeReversed, OnlyAWalkingPlayersFlag)
{
	EXPECT_TRUE(ComputeReversed(true, true, false, false));
	EXPECT_FALSE(ComputeReversed(false, true, false, false));
	EXPECT_FALSE(ComputeReversed(true, false, false, false));
	EXPECT_FALSE(ComputeReversed(true, true, true, false));
	EXPECT_FALSE(ComputeReversed(true, true, false, true));
}

// [MGOOOOOO] A body stands on the floor's of a pair upright and the ceiling's reversed, the same object handed back.
TEST(ComputeGroundOf, TheFloorsUprightTheCeilingsReversed)
{
	EXPECT_EQ(ComputeGroundOf(false, kFloor, kCeiling), kFloor);
	EXPECT_EQ(ComputeGroundOf(true, kFloor, kCeiling), kCeiling);
	const int floorPlane = 1, ceilingPlane = 2;
	EXPECT_EQ(ComputeGroundOf(false, &floorPlane, &ceilingPlane), &floorPlane);
	EXPECT_EQ(ComputeGroundOf(true, &floorPlane, &ceilingPlane), &ceilingPlane);
}

// [MGOOOOOO] Over a body's head is the ceiling's upright and the floor's reversed, always the one ComputeGroundOf leaves.
TEST(ComputeHeadOf, TheCeilingsUprightTheFloorsReversed)
{
	EXPECT_EQ(ComputeHeadOf(false, kFloor, kCeiling), kCeiling);
	EXPECT_EQ(ComputeHeadOf(true, kFloor, kCeiling), kFloor);
	for (bool reversed : {false, true})
		EXPECT_NE(ComputeHeadOf(reversed, kFloor, kCeiling), ComputeGroundOf(reversed, kFloor, kCeiling));
}

// [MGOOOOOO] The gap is the feet over the floor upright, the room over the top under the ceiling reversed, and the two mirror.
TEST(ComputeGroundGap, FloorUprightCeilingReversed)
{
	EXPECT_EQ(ComputeGroundGap(false, 10 * U, 56 * U, kFloor, kCeiling), 10 * U);
	EXPECT_EQ(ComputeGroundGap(true, 62 * U, 56 * U, kFloor, kCeiling), 10 * U);
	EXPECT_EQ(ComputeGroundGap(true, 72 * U, 56 * U, kFloor, kCeiling), 0);
	EXPECT_EQ(ComputeGroundGap(true, 74 * U, 56 * U, kFloor, kCeiling), -2 * U);
	for (int64_t z = -4 * U; z < 80 * U; z += 3 * U + 7)
		EXPECT_EQ(ComputeGroundGap(false, z, 56 * U, kFloor, kCeiling), ComputeGroundGap(true, Mirror(z, 56 * U), 56 * U, kFloor, kCeiling));
}

// [MGOOOOOO] A step's rise is the gap turned round: a new floor 24 over the feet is a 24 rise, and a ceiling 24 under the top too.
TEST(ComputeStepRise, TheGapTurnedRound)
{
	EXPECT_EQ(ComputeStepRise(false, 0, 56 * U, 24 * U, kCeiling), 24 * U);
	EXPECT_EQ(ComputeStepRise(true, 72 * U, 56 * U, kFloor, 104 * U), 24 * U);
	EXPECT_EQ(ComputeStepRise(true, 40 * U, 56 * U, kFloor, 104 * U), -8 * U);
}

// [MGOOOOOO] Head room is P_TryMove's ceilingz - z upright and its mirror reversed, short of the height when the box does not fit.
TEST(ComputeHeadRoom, CeilingUprightFloorReversed)
{
	EXPECT_EQ(ComputeHeadRoom(false, 16 * U, 56 * U, kFloor, 64 * U), 48 * U);
	EXPECT_EQ(ComputeHeadRoom(true, 56 * U, 56 * U, 64 * U, kCeiling), 48 * U);
	EXPECT_EQ(ComputeHeadRoom(false, 16 * U, 56 * U, kFloor, kCeiling), ComputeHeadRoom(true, Mirror(16 * U, 56 * U), 56 * U, kFloor, kCeiling));
}

// [MGOOOOOO] A box rests on the floor upright and hangs its height under the ceiling reversed.
TEST(ComputeRestZ, FloorOrUnderTheCeiling)
{
	EXPECT_EQ(ComputeRestZ(false, 56 * U, 8 * U, kCeiling), 8 * U);
	EXPECT_EQ(ComputeRestZ(true, 56 * U, 8 * U, kCeiling), 72 * U);
}

// [MGOOOOOO] A reversed speed is turned round, both ways, and an added push goes away from the ground.
TEST(ComputeGroundVelZ, TurnedRoundAndBack)
{
	EXPECT_EQ(ComputeGroundVelZ(false, -5 * U), -5 * U);
	EXPECT_EQ(ComputeGroundVelZ(true, -5 * U), 5 * U);
	EXPECT_EQ(ComputeGroundVelZ(true, ComputeGroundVelZ(true, 3 * U + 1)), 3 * U + 1);
	EXPECT_EQ(ComputeAddGroundVelZ(false, 2 * U, 8 * U), 10 * U);
	EXPECT_EQ(ComputeAddGroundVelZ(true, 2 * U, 8 * U), -6 * U);
}

// [MGOOOOOO] One tic's pull is P_ZMovement's velz -= grav upright and velz += grav reversed.
TEST(ComputeGravityVelZ, OnePull)
{
	GravityIn in = { false, false, 3 * U, U, 40 * U, 56 * U, kFloor, kCeiling, kFloor, kCeiling };
	EXPECT_EQ(ComputeGravityVelZ(in), 2 * U);
	in.reversed = true;
	EXPECT_EQ(ComputeGravityVelZ(in), 4 * U);
}

// [MGOOOOOO] Off a ledge from rest the pull doubles, the old ground being the one the box still stands at, unless old ZDoom physics asks otherwise.
TEST(ComputeGravityVelZ, LedgeDoublesFromRest)
{
	// [MGOOOOOO] Upright: the floor fell from 32 to 0 under feet still at 32.
	GravityIn up = { false, false, 0, U, 32 * U, 56 * U, kFloor, kCeiling, 32 * U, kCeiling };
	EXPECT_EQ(ComputeGravityVelZ(up), -2 * U);
	up.noLedgeDouble = true;
	EXPECT_EQ(ComputeGravityVelZ(up), -U);
	up.noLedgeDouble = false;
	up.velz = 1;
	EXPECT_EQ(ComputeGravityVelZ(up), 1 - U);
	up.velz = 0;
	up.z = 31 * U;
	EXPECT_EQ(ComputeGravityVelZ(up), -U);
	up.z = 32 * U;
	up.oldFloorZ = kFloor;
	EXPECT_EQ(ComputeGravityVelZ(up), -U);

	// [MGOOOOOO] Reversed: the ceiling rose from 96 to 128 over a top still at 96, the mirror of the above.
	GravityIn down = { true, false, 0, U, 40 * U, 56 * U, kFloor, kCeiling, kFloor, 96 * U };
	EXPECT_EQ(ComputeGravityVelZ(down), 2 * U);
	down.noLedgeDouble = true;
	EXPECT_EQ(ComputeGravityVelZ(down), U);
	down.noLedgeDouble = false;
	down.velz = 1;
	EXPECT_EQ(ComputeGravityVelZ(down), 1 + U);
	down.velz = 0;
	down.z = 41 * U;
	EXPECT_EQ(ComputeGravityVelZ(down), U);
	down.z = 40 * U;
	down.oldCeilingZ = kCeiling;
	EXPECT_EQ(ComputeGravityVelZ(down), U);
}

// [MGOOOOOO] An eye 41 up from the feet sits 41 down from the top reversed, the mirror of the upright eye.
TEST(ComputeHeightFromFeet, DownFromTheTopReversed)
{
	EXPECT_EQ(ComputeHeightFromFeet(false, 10 * U, 56 * U, 41 * U), 51 * U);
	EXPECT_EQ(ComputeHeightFromFeet(true, 10 * U, 56 * U, 41 * U), 25 * U);
	EXPECT_EQ(ComputeHeightFromFeet(true, Mirror(10 * U, 56 * U), 56 * U, 41 * U), kFloor + kCeiling - 51 * U);
}

// [MGOOOOOO] On a bridge topped at 24 a box at 20 rises 4 to 24; under a bridge bottomed at 104 a reversed box topped at 108 rises 4 to hang at 48.
TEST(ComputeThingRest, OnOrUnder)
{
	const ThingRest up = ComputeThingRest(false, 20 * U, 56 * U, 16 * U, 8 * U);
	EXPECT_EQ(up.rise, 4 * U);
	EXPECT_EQ(up.z, 24 * U);
	const ThingRest down = ComputeThingRest(true, 52 * U, 56 * U, 104 * U, 8 * U);
	EXPECT_EQ(down.rise, 4 * U);
	EXPECT_EQ(down.z, 48 * U);
}

// [MGOOOOOO] A thing past the head upright, past the feet reversed, is far by its gap, at or below 0 once wholly beyond.
TEST(ComputeFarGap, PastTheFarEnd)
{
	EXPECT_EQ(ComputeFarGap(false, 0, 56 * U, 60 * U, 8 * U), -4 * U);
	EXPECT_EQ(ComputeFarGap(false, 0, 56 * U, 50 * U, 8 * U), 6 * U);
	EXPECT_EQ(ComputeFarGap(true, 64 * U, 56 * U, 50 * U, 10 * U), -4 * U);
	EXPECT_EQ(ComputeFarGap(true, 64 * U, 56 * U, 60 * U, 10 * U), 6 * U);
}

// [MGOOOOOO] P_TestMobjZ keeps the highest topped thing upright and the lowest bottomed one reversed.
TEST(ComputeOnmobjPassed, HighestOrLowest)
{
	EXPECT_TRUE(ComputeOnmobjPassed(false, 0, 10 * U, 0, 20 * U));
	EXPECT_FALSE(ComputeOnmobjPassed(false, 0, 20 * U, 0, 10 * U));
	EXPECT_TRUE(ComputeOnmobjPassed(true, 30 * U, 10 * U, 20 * U, 10 * U));
	EXPECT_FALSE(ComputeOnmobjPassed(true, 10 * U, 10 * U, 20 * U, 10 * U));
}

// [MGOOOOOO] P_TestMobjZ stands a box on a thing it touches from its ground side and passes one it only touches with its head.
TEST(ComputeClearOfThing, TouchingTheGroundSideStandsOnIt)
{
	EXPECT_FALSE(ComputeClearOfThing(false, 24 * U, 56 * U, 0, 24 * U));
	EXPECT_TRUE(ComputeClearOfThing(false, 25 * U, 56 * U, 0, 24 * U));
	EXPECT_TRUE(ComputeClearOfThing(false, -56 * U, 56 * U, 0, 24 * U));
	EXPECT_FALSE(ComputeClearOfThing(false, -55 * U, 56 * U, 0, 24 * U));
	EXPECT_FALSE(ComputeClearOfThing(true, -80 * U, 56 * U, -24 * U, 24 * U));
	EXPECT_TRUE(ComputeClearOfThing(true, -81 * U, 56 * U, -24 * U, 24 * U));
	EXPECT_TRUE(ComputeClearOfThing(true, 0, 56 * U, -24 * U, 24 * U));
	EXPECT_FALSE(ComputeClearOfThing(true, -1 * U, 56 * U, -24 * U, 24 * U));
}

// [MGOOOOOO] P_CheckPosition keeps the higher based step thing upright and the lower topped one reversed.
TEST(ComputeStepThingOutranks, HigherBaseOrLowerTop)
{
	EXPECT_TRUE(ComputeStepThingOutranks(false, 9 * U, U, 8 * U, 40 * U));
	EXPECT_FALSE(ComputeStepThingOutranks(false, 8 * U, U, 9 * U, 40 * U));
	EXPECT_TRUE(ComputeStepThingOutranks(true, 0, 10 * U, 5 * U, 6 * U));
	EXPECT_FALSE(ComputeStepThingOutranks(true, 5 * U, 6 * U, 0, 10 * U));
}

// [MGOOOOOO] The step reach grows the box toward the head upright, as realheight + MaxStepHeight, and toward the feet reversed.
TEST(ComputeStepReachBox, TowardTheHeadOrFeet)
{
	const Box up = ComputeStepReachBox(false, 10 * U, 56 * U, 24 * U);
	EXPECT_EQ(up.z, 10 * U);
	EXPECT_EQ(up.height, 80 * U);
	const Box down = ComputeStepReachBox(true, 10 * U, 56 * U, 24 * U);
	EXPECT_EQ(down.z, -14 * U);
	EXPECT_EQ(down.height, 80 * U);
}

// [MGOOOOOO] An item only in the stretched reach is not picked up: above the real top upright, below the real feet reversed.
TEST(ComputePickupInReach, OnlyTheRealBox)
{
	const Box up = ComputeStepReachBox(false, 0, 56 * U, 24 * U);
	EXPECT_TRUE(ComputePickupInReach(false, 55 * U, 8 * U, up.z, up.height, 24 * U));
	EXPECT_FALSE(ComputePickupInReach(false, 56 * U, 8 * U, up.z, up.height, 24 * U));
	const Box down = ComputeStepReachBox(true, 72 * U, 56 * U, 24 * U);
	EXPECT_TRUE(ComputePickupInReach(true, 64 * U, 9 * U, down.z, down.height, 24 * U));
	EXPECT_FALSE(ComputePickupInReach(true, 64 * U, 8 * U, down.z, down.height, 24 * U));
}

// [MGOOOOOO] Stepping onto a blocker is refused for a big step or too little room past it, upright as P_TryMove has it and mirrored reversed.
TEST(ComputeBlockerStepRefused, StepAndRoom)
{
	// [MGOOOOOO] Upright: a crate topped at 24 under ceilings at 128 lets a 56 tall player up a 24 step.
	EXPECT_FALSE(ComputeBlockerStepRefused(false, 0, 56 * U, 24 * U, 0, 24 * U, kCeiling, kCeiling));
	EXPECT_TRUE(ComputeBlockerStepRefused(false, 0, 56 * U, 24 * U, 0, 25 * U, kCeiling, kCeiling));
	EXPECT_TRUE(ComputeBlockerStepRefused(false, 0, 56 * U, 24 * U, 0, 24 * U, 79 * U, kCeiling));
	EXPECT_TRUE(ComputeBlockerStepRefused(false, 0, 56 * U, 24 * U, 0, 24 * U, kCeiling, 79 * U));
	// [MGOOOOOO] Reversed: the same crate hung from the ceiling, bottomed at 104, over floors at 0.
	EXPECT_FALSE(ComputeBlockerStepRefused(true, 72 * U, 56 * U, 24 * U, 104 * U, 24 * U, kFloor, kFloor));
	EXPECT_TRUE(ComputeBlockerStepRefused(true, 72 * U, 56 * U, 24 * U, 103 * U, 25 * U, kFloor, kFloor));
	EXPECT_TRUE(ComputeBlockerStepRefused(true, 72 * U, 56 * U, 24 * U, 104 * U, 24 * U, 49 * U, kFloor));
	EXPECT_TRUE(ComputeBlockerStepRefused(true, 72 * U, 56 * U, 24 * U, 104 * U, 24 * U, kFloor, 49 * U));
}

// [MGOOOOOO] Ground space turns a reversed box over: its top becomes its feet, and the ceiling its floor, both negated.
TEST(ComputeGroundFeetZ, TopNegatedWhenReversed)
{
	EXPECT_EQ(ComputeGroundFeetZ(false, 16 * U, 56 * U), 16 * U);
	EXPECT_EQ(ComputeGroundFeetZ(true, 16 * U, 56 * U), -72 * U);
}

// [MGOOOOOO] A height in ground space is negated only when reversed.
TEST(ComputeGroundZ, NegatedWhenReversed)
{
	EXPECT_EQ(ComputeGroundZ(false, 8 * U), 8 * U);
	EXPECT_EQ(ComputeGroundZ(true, 128 * U), -128 * U);
}

// [MGOOOOOO] secplane_t's PointOnSide before the int cast, TMulScale16 (a, x, b, y, c, z) + d.
int64_t Side(const Plane &p, int64_t x, int64_t y, int64_t z)
{
	return ((p.a * x + p.b * y + p.c * z) >> 16) + p.d;
}

// [MGOOOOOO] A ceiling sloping up an eighth of x, turned over, puts a turned-over top on the same side as the real top, so a floor's slope rules read it.
TEST(ComputeGroundPlane, TurnedOverKeepsTheTopsSide)
{
	const Plane ceiling = { U / 8, 0, -U, 128 * U, -U };
	const Plane turned = ComputeGroundPlane(true, ceiling);
	EXPECT_EQ(turned.a, ceiling.a);
	EXPECT_EQ(turned.b, ceiling.b);
	EXPECT_EQ(turned.c, U);
	EXPECT_EQ(turned.d, ceiling.d);
	EXPECT_EQ(turned.ic, U);
	for (int64_t x = -256 * U; x <= 256 * U; x += 37 * U + 11)
		for (int64_t top = 100 * U; top <= 150 * U; top += 7 * U + 3)
			EXPECT_EQ(Side(turned, x, 5 * U, ComputeGroundZ(true, top)), Side(ceiling, x, 5 * U, top));
	const Plane same = ComputeGroundPlane(false, ceiling);
	EXPECT_EQ(same.c, ceiling.c);
	EXPECT_EQ(same.ic, ceiling.ic);
}

// [MGOOOOOO] The eye stays 4 off the ceiling then 4 off the floor upright, the floor then the ceiling reversed, and the two mirror.
TEST(ComputeClampEyeZ, HeadPlaneThenGround)
{
	const int64_t m = 4 * U;
	EXPECT_EQ(ComputeClampEyeZ(false, 41 * U, kFloor, kCeiling, m, false), 41 * U);
	EXPECT_EQ(ComputeClampEyeZ(false, 126 * U, kFloor, kCeiling, m, false), 124 * U);
	EXPECT_EQ(ComputeClampEyeZ(false, 2 * U, kFloor, kCeiling, m, false), 4 * U);
	EXPECT_EQ(ComputeClampEyeZ(false, 2 * U, kFloor, kCeiling, m, true), 2 * U);
	EXPECT_EQ(ComputeClampEyeZ(true, 2 * U, kFloor, kCeiling, m, false), 4 * U);
	EXPECT_EQ(ComputeClampEyeZ(true, 126 * U, kFloor, kCeiling, m, false), 124 * U);
	EXPECT_EQ(ComputeClampEyeZ(true, 126 * U, kFloor, kCeiling, m, true), 126 * U);
	// [MGOOOOOO] A gap under 8 leaves the eye on the ground's side, 4 off the floor upright and 4 off the ceiling reversed.
	EXPECT_EQ(ComputeClampEyeZ(false, 3 * U, kFloor, 6 * U, m, false), 4 * U);
	EXPECT_EQ(ComputeClampEyeZ(true, 3 * U, kFloor, 6 * U, m, false), 2 * U);
	for (int64_t eye = -8 * U; eye < 140 * U; eye += 5 * U + 3)
		EXPECT_EQ(ComputeClampEyeZ(false, eye, kFloor, kCeiling, m, false), kFloor + kCeiling - ComputeClampEyeZ(true, kFloor + kCeiling - eye, kFloor, kCeiling, m, false));
}

// [MGOOOOOO] On the floor, in water or with harm in the air a special does both; a reversed actor on its ceiling only finds the secret; in the air, nothing.
TEST(ComputeSpecialReach, FloorHazardsNeedTheFloor)
{
	const SpecialReach onFloor = ComputeSpecialReach(true, false, false, false);
	EXPECT_TRUE(onFloor.damage);
	EXPECT_TRUE(onFloor.secret);
	EXPECT_TRUE(ComputeSpecialReach(false, true, false, false).damage);
	EXPECT_TRUE(ComputeSpecialReach(false, false, true, false).damage);
	const SpecialReach ceiling = ComputeSpecialReach(false, false, false, true);
	EXPECT_FALSE(ceiling.damage);
	EXPECT_TRUE(ceiling.secret);
	const SpecialReach aloft = ComputeSpecialReach(false, false, false, false);
	EXPECT_FALSE(aloft.damage);
	EXPECT_FALSE(aloft.secret);
}

// [MGOOOOOO] A box changing height keeps its feet, its z upright and its top reversed, and back again.
TEST(ComputeFeetKeptZ, FeetOrTopKept)
{
	EXPECT_EQ(ComputeFeetKeptZ(false, 10 * U, 56 * U, 28 * U), 10 * U);
	EXPECT_EQ(ComputeFeetKeptZ(true, 10 * U, 56 * U, 28 * U), 38 * U);
	EXPECT_EQ(ComputeFeetKeptZ(true, 38 * U, 28 * U, 56 * U), 10 * U);
}

// [MGOOOOOO] What a hit height covers of a body, lower or taller than it, is upright's mirrored.
TEST(ComputeFeetKeptZ, AHitHeightIsCountedFromTheFeet)
{
	const int64_t z = 40 * U, height = 56 * U;
	for (int64_t hit : { 28 * U, 56 * U, 96 * U })
	{
		EXPECT_EQ(ComputeFeetKeptZ(false, z, height, hit), z);
		EXPECT_EQ(ComputeFeetKeptZ(true, Mirror(z, height), height, hit), Mirror(z, hit));
	}
}

// [MGOOOOOO] A player that can crouch takes the crouched height, or none as a spectator, one that cannot stands, and a dead one keeps what its death left.
TEST(ComputeCrouchedHeight, CrouchedStandingOrLeftByADeath)
{
	EXPECT_EQ(ComputeCrouchedHeight(true, false, true, 40 * U, 56 * U, 28 * U), 28 * U);
	EXPECT_EQ(ComputeCrouchedHeight(true, true, true, 40 * U, 56 * U, 28 * U), 0);
	EXPECT_EQ(ComputeCrouchedHeight(false, false, true, 40 * U, 56 * U, 28 * U), 56 * U);
	EXPECT_EQ(ComputeCrouchedHeight(false, false, false, 14 * U, 56 * U, 28 * U), 14 * U);
}

// [MGOOOOOO] A crouch steps down to its class's lowest and up to standing, never past either.
TEST(ComputeCrouchStep, HeldBetweenLowestAndStanding)
{
	const int64_t step = U / 12;
	EXPECT_EQ(ComputeCrouchStep(U, -step, U / 2, U), U - step);
	EXPECT_EQ(ComputeCrouchStep(U / 2 + 2, -step, U / 2, U), U / 2);
	EXPECT_EQ(ComputeCrouchStep(U / 2, step, U / 2, U), U / 2 + step);
	EXPECT_EQ(ComputeCrouchStep(U - 2, step, U / 2, U), U);
}

// [MGOOOOOO] A surface's friction is taken when touched, its own, and lower than found or the first, as P_GetFriction takes a floor's.
TEST(ComputeTakesSurfaceFriction, TouchedOwnAndLower)
{
	const int64_t orig = 0xe800;
	EXPECT_TRUE(ComputeTakesSurfaceFriction(true, 0xf900, orig, orig));
	EXPECT_TRUE(ComputeTakesSurfaceFriction(true, 0xd000, 0xf900, orig));
	EXPECT_FALSE(ComputeTakesSurfaceFriction(true, 0xf900, 0xd000, orig));
	EXPECT_FALSE(ComputeTakesSurfaceFriction(false, 0xd000, orig, orig));
	EXPECT_FALSE(ComputeTakesSurfaceFriction(true, 0, orig, orig));
}

// [MGOOOOOO] Only a reversed actor is turned over, and not when it keeps its own sprite.
TEST(ComputeHalfTurned, ReversedUnlessKept)
{
	EXPECT_TRUE(ComputeHalfTurned(true, false));
	EXPECT_FALSE(ComputeHalfTurned(true, true));
	EXPECT_FALSE(ComputeHalfTurned(false, false));
}

// [MGOOOOOO] The two bits follow the pawn both ways, a flagged pawn that isn't reversed (a spectator's) gives none, and other bits stay the actor's own.
TEST(ComputeTakenFlags, TheTwoBitsFollowThePawn)
{
	EXPECT_EQ(ComputeTakenFlags(0x10u, 0x1u, true, 0x1u, 0x2u), 0x11u);
	EXPECT_EQ(ComputeTakenFlags(0x13u, 0x20u, false, 0x1u, 0x2u), 0x10u);
	EXPECT_EQ(ComputeTakenFlags(0x0u, 0x23u, true, 0x1u, 0x2u), 0x3u);
	EXPECT_EQ(ComputeTakenFlags(0x1u, 0x1u, false, 0x1u, 0x2u), 0x0u);
}

// [MGOOOOOO] The other side's rotation: 0 stays 0, 90 degrees round becomes 270, and the back stays the back.
TEST(ComputeHalfTurnViewAngle, TheOtherSide)
{
	EXPECT_EQ(ComputeHalfTurnViewAngle(0u), 0u);
	EXPECT_EQ(ComputeHalfTurnViewAngle(0x40000000u), 0xc0000000u);
	EXPECT_EQ(ComputeHalfTurnViewAngle(0x80000000u), 0x80000000u);
	EXPECT_EQ(ComputeHalfTurnViewAngle(0x20000001u), 0xdfffffffu);
}

// [MGOOOOOO] A 40 tall sprite standing on a 56 tall actor at 72 is turned over to hang from its top at 128.
TEST(ComputeHalfTurnEdges, HangsFromTheTop)
{
	const Edges e = ComputeHalfTurnEdges(112.f, 72.f, 72.f, 56.f);
	EXPECT_FLOAT_EQ(e.top, 128.f);
	EXPECT_FLOAT_EQ(e.bottom, 88.f);
}

// [MGOOOOOO] Ground space keeps edges upright, negates and swaps them reversed, and turns them back with a second call.
TEST(ComputeGroundEdges, NegatedAndSwappedReversed)
{
	const Edges up = ComputeGroundEdges(false, 128.f, 88.f);
	EXPECT_FLOAT_EQ(up.top, 128.f);
	EXPECT_FLOAT_EQ(up.bottom, 88.f);
	const Edges g = ComputeGroundEdges(true, 128.f, 88.f);
	EXPECT_FLOAT_EQ(g.top, -88.f);
	EXPECT_FLOAT_EQ(g.bottom, -128.f);
	const Edges back = ComputeGroundEdges(true, g.top, g.bottom);
	EXPECT_FLOAT_EQ(back.top, 128.f);
	EXPECT_FLOAT_EQ(back.bottom, 88.f);
}

// [MGOOOOOO] A missile 8 tall from 32 over the feet of a box at 10, 56 tall, spans 42 to 50; reversed it hangs from 32 under the top, 26 to 34, the mirror's span.
TEST(ComputeSpawnRise, HangsFromUnderTheTop)
{
	EXPECT_EQ(ComputeSpawnRise(false, 56 * U, 32 * U, 8 * U), 32 * U);
	EXPECT_EQ(ComputeSpawnRise(true, 56 * U, 32 * U, 8 * U), 16 * U);
	const int64_t up = 10 * U + ComputeSpawnRise(false, 56 * U, 32 * U, 8 * U);
	const int64_t rev = Mirror(10 * U, 56 * U) + ComputeSpawnRise(true, 56 * U, 32 * U, 8 * U);
	EXPECT_EQ(rev, Mirror(up, 8 * U));
}

// [MGOOOOOO] Upright the floorclip sinks the spawn as Doom's arithmetic does; reversed no floor clips the feet, and a point hangs at the height itself.
TEST(ComputeSpawnZ, FloorclipSinksOnlyUpright)
{
	EXPECT_EQ(ComputeSpawnZ(false, 10 * U, 56 * U, 4 * U, 32 * U, 8 * U), 38 * U);
	EXPECT_EQ(ComputeSpawnZ(true, 10 * U, 56 * U, 4 * U, 32 * U, 8 * U), 26 * U);
	EXPECT_EQ(ComputeSpawnZ(true, 10 * U, 56 * U, 4 * U, 32 * U, 0), 34 * U);
	EXPECT_EQ(ComputeSpawnZ(true, Mirror(10 * U, 56 * U), 56 * U, 0, 36 * U, 0), kFloor + kCeiling - ComputeSpawnZ(false, 10 * U, 56 * U, 0, 36 * U, 0));
}

// [MGOOOOOO] Upright a missile under the floor is lifted onto it; reversed one past the ceiling is lowered to hang from it, and one clear of either stays.
TEST(ComputeSpawnClampZ, KeptFromItsGround)
{
	EXPECT_EQ(ComputeSpawnClampZ(false, -2 * U, 8 * U, 0, 128 * U), 0);
	EXPECT_EQ(ComputeSpawnClampZ(false, 3 * U, 8 * U, 0, 128 * U), 3 * U);
	EXPECT_EQ(ComputeSpawnClampZ(true, 122 * U, 8 * U, 0, 128 * U), 120 * U);
	EXPECT_EQ(ComputeSpawnClampZ(true, 117 * U, 8 * U, 0, 128 * U), 117 * U);
	EXPECT_EQ(ComputeSpawnClampZ(true, 120 * U, 8 * U, 0, 128 * U), 120 * U);
}

// [MGOOOOOO] Offsets keep their sign upright and turn over reversed, an angle's bits wrapping the way angle_t does.
TEST(ComputeBodyAxis, TurnsOverReversed)
{
	EXPECT_EQ(ComputeBodyAxis(false, 10 * U), 10 * U);
	EXPECT_EQ(ComputeBodyAxis(true, 10 * U), -10 * U);
	EXPECT_EQ(ComputeBodyAxis(true, -3), 3);
	EXPECT_EQ((uint32_t)ComputeBodyAxis(true, (int64_t)(uint32_t)5), 0xFFFFFFFBu);
	EXPECT_EQ((uint32_t)ComputeBodyAxis(true, (int64_t)(uint32_t)0x80000000u), 0x80000000u);
}

// [MGOOOOOO] A pitch in degrees, as DECORATE reads a reversed player's own, turns over and back exactly.
TEST(ComputeBodyAxis, TurnsDegreesOverAndBack)
{
	EXPECT_EQ(ComputeBodyAxis(false, 10.546875), 10.546875);
	EXPECT_EQ(ComputeBodyAxis(true, 10.546875), -10.546875);
	EXPECT_EQ(ComputeBodyAxis(true, ComputeBodyAxis(true, -7.25)), -7.25);
}

// [MGOOOOOO] Relative speeds turn over only for a reversed caller; absolute ones never do.
TEST(ComputeChangeVelocityFrame, TurnsRelativeSpeedsOfAReversedCaller)
{
	const BodyVelocity in = { 3 * U, 5 * U };
	const BodyVelocity rev = ComputeChangeVelocityFrame(true, true, in);
	EXPECT_EQ(rev.side, -3 * U);
	EXPECT_EQ(rev.up, -5 * U);
	const BodyVelocity up = ComputeChangeVelocityFrame(false, true, in);
	EXPECT_EQ(up.side, 3 * U);
	EXPECT_EQ(up.up, 5 * U);
	const BodyVelocity abs = ComputeChangeVelocityFrame(true, false, in);
	EXPECT_EQ(abs.side, 3 * U);
	EXPECT_EQ(abs.up, 5 * U);
}

// [MGOOOOOO] Upright nothing turns; reversed the side offset, side speed and turn turn over unless absolute, and the vertical speed turns over even then.
TEST(ComputeSpawnItemExFrame, TurnsWhatIsGivenInItsFrame)
{
	const SpawnFrame in = { 8 * U, 3 * U, 4 * U, 0x10000000u };
	const SpawnFrame up = ComputeSpawnItemExFrame(false, in, false, false, false);
	EXPECT_EQ(up.side, 8 * U);
	EXPECT_EQ(up.sideVel, 3 * U);
	EXPECT_EQ(up.upVel, 4 * U);
	EXPECT_EQ(up.turn, 0x10000000u);
	const SpawnFrame rev = ComputeSpawnItemExFrame(true, in, false, false, false);
	EXPECT_EQ(rev.side, -8 * U);
	EXPECT_EQ(rev.sideVel, -3 * U);
	EXPECT_EQ(rev.upVel, -4 * U);
	EXPECT_EQ(rev.turn, 0xF0000000u);
	const SpawnFrame abs = ComputeSpawnItemExFrame(true, in, true, true, true);
	EXPECT_EQ(abs.side, 8 * U);
	EXPECT_EQ(abs.sideVel, 3 * U);
	EXPECT_EQ(abs.upVel, -4 * U);
	EXPECT_EQ(abs.turn, 0x10000000u);
}

TEST(ComputeViewTurned, ReversedWithTheSettingOn)
{
	EXPECT_TRUE(ComputeViewTurned(true, true));
	EXPECT_FALSE(ComputeViewTurned(true, false));
	EXPECT_FALSE(ComputeViewTurned(false, true));
}

TEST(ComputeFlipRollStep, EasesHalfATurnOverTenTics)
{
	EXPECT_DOUBLE_EQ(ComputeFlipRollStep(0.0, true, kFlipRollMs / 2.0), 90.0);
	EXPECT_DOUBLE_EQ(ComputeFlipRollStep(90.0, true, kFlipRollMs), 180.0);   // [MGOOOOOO] stops at the half turn
	EXPECT_DOUBLE_EQ(ComputeFlipRollStep(180.0, false, kFlipRollMs / 4.0), 135.0);
	EXPECT_DOUBLE_EQ(ComputeFlipRollStep(45.0, false, kFlipRollMs), 0.0);   // [MGOOOOOO] and at level
	EXPECT_DOUBLE_EQ(ComputeFlipRollStep(60.0, true, -5.0), 60.0);          // [MGOOOOOO] time running back moves nothing
	EXPECT_DOUBLE_EQ(ComputeFlipRollStep(180.0, true, 10.0), 180.0);
}

TEST(ComputePitchRange, TurnedOverReversed)
{
	const PitchRange up = ComputePitchRange(false, -32, 56);
	EXPECT_EQ(up.least, -32);
	EXPECT_EQ(up.most, 56);
	const PitchRange rev = ComputePitchRange(true, -32, 56);
	EXPECT_EQ(rev.least, -56);
	EXPECT_EQ(rev.most, 32);
}

TEST(ComputeGroundMoving, TheFloorUprightTheCeilingReversed)
{
	EXPECT_TRUE(ComputeGroundMoving(false, true, false));
	EXPECT_FALSE(ComputeGroundMoving(false, false, true));
	EXPECT_TRUE(ComputeGroundMoving(true, false, true));
	EXPECT_FALSE(ComputeGroundMoving(true, true, false));
}

TEST(ComputePredictLeftGround, OffAStillGroundOnNoThing)
{
	// [MGOOOOOO] Upright, the engine's own test: above a floor that is not moving, on no thing.
	EXPECT_TRUE(ComputePredictLeftGround(false, false, 4 * U, false, true));
	EXPECT_FALSE(ComputePredictLeftGround(false, true, 4 * U, false, false));
	EXPECT_FALSE(ComputePredictLeftGround(false, false, 0, false, false));
	EXPECT_FALSE(ComputePredictLeftGround(false, false, 4 * U, true, false));
	// [MGOOOOOO] Reversed, below a ceiling that is not moving, whatever its floor does.
	EXPECT_TRUE(ComputePredictLeftGround(true, false, 4 * U, true, false));
	EXPECT_FALSE(ComputePredictLeftGround(true, false, 4 * U, false, true));
}

TEST(ComputeOnMovingGround, TouchingAMovingGround)
{
	EXPECT_TRUE(ComputeOnMovingGround(false, 0, true, false));
	EXPECT_TRUE(ComputeOnMovingGround(false, -U, true, false));
	EXPECT_FALSE(ComputeOnMovingGround(false, U, true, false));
	EXPECT_FALSE(ComputeOnMovingGround(false, 0, false, true));
	EXPECT_TRUE(ComputeOnMovingGround(true, 0, false, true));
	EXPECT_FALSE(ComputeOnMovingGround(true, 0, true, false));
}

TEST(ComputeFollowsGround, StillWithinASlowMoveOrRiding)
{
	EXPECT_TRUE(ComputeFollowsGround(0, false, 8 * U, 8 * U));
	EXPECT_FALSE(ComputeFollowsGround(0, false, 8 * U, 8 * U + 1));
	EXPECT_FALSE(ComputeFollowsGround(0, false, kFollowMoveLimit, U));
	EXPECT_TRUE(ComputeFollowsGround(0, true, kFollowMoveLimit, 100 * U));
	EXPECT_FALSE(ComputeFollowsGround(U, true, U, 0));
}

TEST(ComputeUnlaggedGroundZ, MirroredPullOntoTheGroundAsItStoodThen)
{
	const int64_t h = 56 * U;
	// [MGOOOOOO] Upright, the engine's own rule: on the server's floor at 32, the floor at 16 back then, pulled down to it unless falling.
	EXPECT_EQ(ComputeUnlaggedGroundZ(false, true, 32 * U, h, 0, 32 * U, kCeiling, 16 * U, kCeiling), 16 * U);
	EXPECT_EQ(ComputeUnlaggedGroundZ(false, true, 32 * U, h, U, 32 * U, kCeiling, 16 * U, kCeiling), 16 * U);
	EXPECT_EQ(ComputeUnlaggedGroundZ(false, true, 32 * U, h, -U, 32 * U, kCeiling, 16 * U, kCeiling), 32 * U);
	EXPECT_EQ(ComputeUnlaggedGroundZ(false, false, 32 * U, h, 0, 32 * U, kCeiling, 16 * U, kCeiling), 32 * U);
	EXPECT_EQ(ComputeUnlaggedGroundZ(false, true, 40 * U, h, 0, 32 * U, kCeiling, 16 * U, kCeiling), 40 * U);
	EXPECT_EQ(ComputeUnlaggedGroundZ(false, true, 32 * U, h, 0, 32 * U, kCeiling, 32 * U, kCeiling), 32 * U);
	// [MGOOOOOO] Reversed, the mirror: under the server's ceiling, which stood higher back then, raised to it unless falling up.
	EXPECT_EQ(ComputeUnlaggedGroundZ(true, true, kCeiling - 32 * U - h, h, 0, kFloor, kCeiling - 32 * U, kFloor, kCeiling - 16 * U), kCeiling - 16 * U - h);
	EXPECT_EQ(ComputeUnlaggedGroundZ(true, true, kCeiling - 32 * U - h, h, U, kFloor, kCeiling - 32 * U, kFloor, kCeiling - 16 * U), kCeiling - 32 * U - h);
}

// [MGOOOOOO] A whirlwind's lift, 5 faster a tic to 12: off the floor upright, off the ceiling (so down) reversed, and a faster rise brought down to the cap.
TEST(ComputeCappedLift, AwayFromTheGroundToTheCap)
{
	for (int64_t v = -20 * U; v <= 20 * U; v += U)
	{
		const int64_t up = ComputeCappedLift(false, v, 5 * U, 12 * U);
		EXPECT_EQ(up, v + 5 * U > 12 * U ? 12 * U : v + 5 * U);
		EXPECT_EQ(ComputeCappedLift(true, -v, 5 * U, 12 * U), -up);
	}
}

// [MGOOOOOO] Upright the plain difference of two bottoms, reversed that of two tops turned over, whatever the other's height.
TEST(ComputeFeetOver, BottomsUprightTopsReversed)
{
	const int64_t h = 56 * U;
	EXPECT_EQ(ComputeFeetOver(false, 80 * U, h, 16 * U, 8 * U), 64 * U);
	EXPECT_EQ(ComputeFeetOver(true, Mirror(80 * U, h), h, Mirror(16 * U, 8 * U), 8 * U), 64 * U);
	EXPECT_EQ(ComputeFeetOver(true, 0, h, 100 * U, 8 * U), 52 * U);
}

// [MGOOOOOO] Every feet height against every pair of slab faces: upright the engine's own rule, and on the mirror the same slab is the other plane.
TEST(ComputeSlabSides, TheEnginesRuleAndItsMirror)
{
	const int64_t h = 24 * U, step = 16 * U, s = 4 * U;
	const Planes room{ kFloor, kCeiling };
	int floors = 0, ceilings = 0;
	for (int64_t z = -8 * U; z <= 112 * U; z += s)
	{
		for (int64_t bottom = -8 * U; bottom <= 136 * U; bottom += s)
		{
			for (int64_t top = bottom; top <= 136 * U; top += s)
			{
				for (const bool steps : { false, true })
				{
					const SlabSides up = ComputeSlabSides(false, z, h, step, steps, Planes{ bottom, top }, room);
					ASSERT_EQ(up.floor, top > room.floorZ && (top <= z || (steps && bottom < z && top < z + step)));
					ASSERT_EQ(up.ceiling, bottom <= room.ceilingZ && bottom > z + h);
					const SlabSides rev = ComputeSlabSides(true, Mirror(z, h), h, step, steps, Planes{ Mirror(top, 0), Mirror(bottom, 0) }, room);
					ASSERT_EQ(rev.ceiling, up.floor);
					ASSERT_EQ(rev.floor, up.ceiling);
					floors += up.floor;
					ceilings += up.ceiling;
				}
			}
		}
	}
	EXPECT_GT(floors, 0);
	EXPECT_GT(ceilings, 0);
}

TEST(ComputeReversedHeldPlanes, CeilingHeldAtTheTopFloorKept)
{
	const int64_t h = 56 * U;
	const Planes old{ 0, 256 * U };
	// [MGOOOOOO] The box's ceiling cuts into the top and its floor rose past the feet: the ceiling held at the top, the old floor kept.
	const Planes held = ComputeReversedHeldPlanes(false, 64 * U, h, Planes{ 80 * U, 112 * U }, old);
	EXPECT_EQ(held.floorZ, 0);
	EXPECT_EQ(held.ceilingZ, 120 * U);
	// [MGOOOOOO] A box clear of the body is taken as it is, and the console player always takes the box's.
	const Planes clear = ComputeReversedHeldPlanes(false, 64 * U, h, Planes{ 8 * U, 128 * U }, old);
	EXPECT_EQ(clear.floorZ, 8 * U);
	EXPECT_EQ(clear.ceilingZ, 128 * U);
	const Planes mine = ComputeReversedHeldPlanes(true, 64 * U, h, Planes{ 80 * U, 112 * U }, old);
	EXPECT_EQ(mine.floorZ, 80 * U);
	EXPECT_EQ(mine.ceilingZ, 112 * U);
}

} // namespace

TEST(ComputeOpeningSide, HigherUnlessASlopeMeetsWithinTheFudge)
{
	// [MGOOOOOO] Far apart, or with no actor's spot, the higher ground wins whatever slopes.
	EXPECT_EQ(ComputeOpeningSide(false, 1000, 0, false, false), OpeningSide::Front);
	EXPECT_EQ(ComputeOpeningSide(false, 0, 1000, false, false), OpeningSide::Back);
	EXPECT_EQ(ComputeOpeningSide(false, -kOpeningFudge - 1, 0, true, false), OpeningSide::Back);
	EXPECT_EQ(ComputeOpeningSide(true, 10, 0, false, true), OpeningSide::Front);
	EXPECT_EQ(ComputeOpeningSide(true, 0, 10, true, false), OpeningSide::Back);
	// [MGOOOOOO] Within the fudge, a flat front, then a flat back, then the actor's own side.
	EXPECT_EQ(ComputeOpeningSide(false, -kOpeningFudge, 0, true, true), OpeningSide::Front);
	EXPECT_EQ(ComputeOpeningSide(false, kOpeningFudge, 0, false, true), OpeningSide::Back);
	EXPECT_EQ(ComputeOpeningSide(false, 0, 0, false, false), OpeningSide::ActorsSide);
}
