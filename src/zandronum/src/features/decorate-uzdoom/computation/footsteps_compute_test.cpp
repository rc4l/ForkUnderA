// [Doruk-Aksoy] MakeFootsteps' cadence: distance and delay terrains, run toggles, standing and airborne tics, and the feet.
#include "footsteps_compute.h"
#include <gtest/gtest.h>

namespace {

ZxFootstepTic Walk(double speed, double stepDistance, int walkTics, int runTics)
{
	ZxFootstepTic tic = {};
	tic.onFloor = true;
	tic.moving = true;
	tic.speed = speed;
	tic.stepDistance = stepDistance;
	tic.walkStepTics = walkTics;
	tic.runStepTics = runTics;
	return tic;
}

}

TEST(FootstepTic, AnAirbornePawnKeepsItsCadence) {
	ZxFootstepState s = { 3, 12.0, true };
	ZxFootstepTic tic = Walk(10, 0, 10, 5);
	tic.onFloor = false;
	EXPECT_EQ(ComputeFootstepTic(s, tic), 0);
	EXPECT_EQ(s.counter, 3);
	EXPECT_EQ(s.length, 12.0);
	EXPECT_TRUE(s.foot);
}

TEST(FootstepTic, StandingStillResetsEverything) {
	ZxFootstepState s = { 3, 12.0, true };
	ZxFootstepTic tic = Walk(0, 40, 10, 5);
	tic.moving = false;
	EXPECT_EQ(ComputeFootstepTic(s, tic), 0);
	EXPECT_EQ(s.counter, 0);
	EXPECT_EQ(s.length, 40.0);
	EXPECT_FALSE(s.foot);
}

TEST(FootstepTic, ADelayTerrainStepsOnItsFirstTicThenEveryDelay) {
	ZxFootstepState s = { 0, 0, false };
	const ZxFootstepTic tic = Walk(8, 0, 3, 2);
	int steps[7];
	for (int i = 0; i < 7; i++)
		steps[i] = ComputeFootstepTic(s, tic);
	const int want[7] = { 1, 0, 0, 1, 0, 0, 1 };
	for (int i = 0; i < 7; i++)
		EXPECT_EQ(steps[i], want[i]) << i;
}

TEST(FootstepTic, RunningUsesTheRunDelay) {
	ZxFootstepState s = { 0, 5, false };
	ZxFootstepTic tic = Walk(16, 0, 3, 2);
	tic.running = true;
	EXPECT_EQ(ComputeFootstepTic(s, tic), 1);
	EXPECT_EQ(s.length, 0.0);
	EXPECT_EQ(ComputeFootstepTic(s, tic), 0);
	EXPECT_EQ(ComputeFootstepTic(s, tic), 1);
}

TEST(FootstepTic, ATerrainWithNoDelayOrDistanceNeverSteps) {
	ZxFootstepState s = { 0, 0, false };
	EXPECT_EQ(ComputeFootstepTic(s, Walk(8, 0, 0, 0)), 0);
}

TEST(FootstepTic, StartingOrStoppingARunRestartsTheCadence) {
	ZxFootstepState s = { 2, 7, false };
	ZxFootstepTic tic = Walk(8, 0, 3, 2);
	tic.runToggled = true;
	EXPECT_EQ(ComputeFootstepTic(s, tic), 1);
	EXPECT_EQ(s.counter, 1);
}

TEST(FootstepTic, ADistanceTerrainStepsEachStepDistanceCovered) {
	ZxFootstepState s = { 4, 32, false };
	const ZxFootstepTic tic = Walk(10, 32, 3, 2);
	EXPECT_EQ(ComputeFootstepTic(s, tic), 1);
	EXPECT_EQ(s.counter, 0);
	EXPECT_DOUBLE_EQ(s.length, 10.0);
	EXPECT_EQ(ComputeFootstepTic(s, tic), 0);
	EXPECT_EQ(ComputeFootstepTic(s, tic), 0);
	EXPECT_EQ(ComputeFootstepTic(s, tic), 1);
	EXPECT_DOUBLE_EQ(s.length, 8.0);
}

TEST(FootstepTic, ADistanceTerrainUnderItsMinimumSpeedStaysPrimed) {
	ZxFootstepState s = { 0, 3, false };
	ZxFootstepTic tic = Walk(2, 32, 3, 2);
	tic.stepDistanceMinVel = 2;
	EXPECT_EQ(ComputeFootstepTic(s, tic), 0);
	EXPECT_EQ(s.length, 32.0);
}

TEST(FootstepTic, AFastPawnTakesSeveralStepsInATic) {
	ZxFootstepState s = { 0, 0, false };
	EXPECT_EQ(ComputeFootstepTic(s, Walk(25, 8, 3, 2)), 3);
	EXPECT_DOUBLE_EQ(s.length, 1.0);
}

TEST(FootstepTic, AHostileStepDistanceIsCappedAtTheLimit) {
	ZxFootstepState s = { 0, 0, false };
	EXPECT_EQ(ComputeFootstepTic(s, Walk(30, 0.001, 3, 2)), kMaxFootstepsPerTic);
	EXPECT_DOUBLE_EQ(s.length, 0.001);
}

TEST(FootstepSound, TheGenericSoundWinsAndLeavesTheFeet) {
	ZxFootstepState s = { 0, 0, true };
	EXPECT_EQ(ComputeFootstepSound(s, true), kFootstepGeneric);
	EXPECT_TRUE(s.foot);
}

TEST(FootstepSound, TheFeetAlternateLeftFirst) {
	ZxFootstepState s = { 0, 0, false };
	EXPECT_EQ(ComputeFootstepSound(s, false), kFootstepLeft);
	EXPECT_EQ(ComputeFootstepSound(s, false), kFootstepRight);
	EXPECT_EQ(ComputeFootstepSound(s, false), kFootstepLeft);
}

TEST(SteadyMoveSpeed, DoomsWalkAndRunTopSpeeds) {
	EXPECT_NEAR(ComputeSteadyMoveSpeed(0x19, 1.0, 0.09375), 8.333, 0.001);
	EXPECT_NEAR(ComputeSteadyMoveSpeed(0x32, 1.0, 0.09375), 16.667, 0.001);
	EXPECT_NEAR(ComputeSteadyMoveSpeed(0x32, 0.5, 0.09375), 8.333, 0.001);
	EXPECT_EQ(ComputeSteadyMoveSpeed(0x32, 1.0, 0), 0.0);
}

TEST(RemoteStride, AHeldMoveWalksOrRunsAndACoastDoesNot) {
	EXPECT_TRUE(ComputeRemoteStride(4, 2, 8.33, 16.67).moving);
	EXPECT_FALSE(ComputeRemoteStride(4, 2, 8.33, 16.67).running);
	EXPECT_TRUE(ComputeRemoteStride(16.67, 16.67, 8.33, 16.67).running);
	EXPECT_FALSE(ComputeRemoteStride(15.1, 16.67, 8.33, 16.67).moving);
	EXPECT_FALSE(ComputeRemoteStride(0.9, 0.5, 8.33, 16.67).moving);
}

TEST(CommandRunning, AMovePastTheWalkTableRunsEitherWay) {
	EXPECT_FALSE(ComputeCommandRunning(0x19 << 8, 0x18 << 8, 0x19 << 8, 0x18 << 8));
	EXPECT_TRUE(ComputeCommandRunning(-(0x32 << 8), 0, 0x19 << 8, 0x18 << 8));
	EXPECT_TRUE(ComputeCommandRunning(0, -(0x28 << 8), 0x19 << 8, 0x18 << 8));
	EXPECT_FALSE(ComputeCommandRunning(0, 0, 0x19 << 8, 0x18 << 8));
}
