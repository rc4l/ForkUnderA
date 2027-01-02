// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

// [Doruk-Aksoy] Tests for the sv_accuratecrosshair maths: every shot, flown from its muzzle, must pass through the point the eye aims at.
#include "features/accurate-aim/computation/accurateaim_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>

using zx::accurateaim::AimPassFacts;
using zx::accurateaim::AimTurn;
using zx::accurateaim::AimVec;
using zx::accurateaim::ComputeAimPasses;
using zx::accurateaim::ComputeMuzzleAim;
using zx::accurateaim::ComputeNearestFineTurn;
using zx::accurateaim::kNearestAim;

namespace
{
	const double kPi = 3.14159265358979323846;
	const double kBam = kPi / 2147483648.0;
	const AimVec kEye = { 100.0, -50.0, 41.0 };

	AimVec Direction(double yaw, double pitchDown)
	{
		return AimVec{ std::cos(pitchDown) * std::cos(yaw), std::cos(pitchDown) * std::sin(yaw), -std::sin(pitchDown) };
	}

	// [Doruk-Aksoy] How far the line the turn gives passes from the point the eye sees at this distance.
	double Miss(const AimTurn &turn, const AimVec &muzzle, const AimVec &dir, double distance)
	{
		const AimVec to = { kEye.x + dir.x * distance - muzzle.x, kEye.y + dir.y * distance - muzzle.y, kEye.z + dir.z * distance - muzzle.z };
		const AimVec flown = Direction(turn.angle * kBam, turn.pitch * kBam);
		const double along = to.x * flown.x + to.y * flown.y + to.z * flown.z;
		return std::sqrt(std::fmax(0.0, to.x * to.x + to.y * to.y + to.z * to.z - along * along));
	}
}

TEST(ComputeMuzzleAim, LandsOnTheAimedPointFromAnyMuzzleAtAnyAngle)
{
	// [Doruk-Aksoy] Q-Zandronum divides a side offset by the cosine of the facing angle, so every quadrant and the axes between them count.
	for (int yawDeg = 0; yawDeg < 360; yawDeg += 15) {
		for (double pitchDeg : { -60.0, -10.0, 0.0, 25.0, 80.0 }) {
			for (double side : { -10.0, 0.0, 8.0 }) {
				for (double distance : { 64.0, 300.0, 4000.0 }) {
					const double yaw = yawDeg * kPi / 180.0;
					const AimVec dir = Direction(yaw, pitchDeg * kPi / 180.0);
					const AimVec muzzle = { kEye.x + side * std::sin(yaw), kEye.y - side * std::cos(yaw), kEye.z - 9.0 };
					const AimTurn turn = ComputeMuzzleAim(kEye, dir, distance, muzzle, 0);
					SCOPED_TRACE(testing::Message() << "yaw " << yawDeg << " pitch " << pitchDeg << " side " << side << " distance " << distance);
					EXPECT_LT(Miss(turn, muzzle, dir, distance), 0.001);
				}
			}
		}
	}
}

TEST(ComputeMuzzleAim, KeepsTheAimOfAMuzzleAtTheEye)
{
	const AimTurn turn = ComputeMuzzleAim(kEye, Direction(kPi / 2, 0.0), 500.0, kEye, 0);
	EXPECT_NEAR(1073741824.0, turn.angle, 2.0);
	EXPECT_NEAR(0.0, turn.pitch, 2.0);
}

TEST(ComputeMuzzleAim, PitchesAMuzzleUnderTheEyeUp)
{
	const AimVec muzzle = { kEye.x, kEye.y, kEye.z - 9.0 };
	const AimTurn turn = ComputeMuzzleAim(kEye, AimVec{ 1.0, 0.0, 0.0 }, 90.0, muzzle, 0);
	EXPECT_LT(turn.pitch, 0);
	EXPECT_NEAR(-std::atan2(9.0, 90.0), turn.pitch * kBam, 1e-6);
}

TEST(ComputeMuzzleAim, TurnsNoFurtherForAnythingNearerThanTheCutoff)
{
	const AimVec muzzle = { kEye.x, kEye.y - 8.0, kEye.z - 9.0 };
	const AimVec dir = { 1.0, 0.0, 0.0 };
	const AimTurn atCutoff = ComputeMuzzleAim(kEye, dir, kNearestAim, muzzle, 0);
	for (double distance : { 0.0, 10.0, 63.9 }) {
		const AimTurn nearer = ComputeMuzzleAim(kEye, dir, distance, muzzle, 0);
		EXPECT_EQ(atCutoff.angle, nearer.angle);
		EXPECT_EQ(atCutoff.pitch, nearer.pitch);
	}
}

TEST(ComputeMuzzleAim, KeepsTheAskedAngleStraightUpAndDown)
{
	const AimVec muzzle = { kEye.x, kEye.y, kEye.z - 9.0 };
	const AimTurn up = ComputeMuzzleAim(kEye, AimVec{ 0.0, 0.0, 1.0 }, 200.0, muzzle, 12345u);
	EXPECT_EQ(12345u, up.angle);
	EXPECT_NEAR(-kPi / 2, up.pitch * kBam, 1e-6);
	const AimTurn down = ComputeMuzzleAim(kEye, AimVec{ 0.0, 0.0, -1.0 }, 200.0, muzzle, 12345u);
	EXPECT_EQ(12345u, down.angle);
	EXPECT_NEAR(kPi / 2, down.pitch * kBam, 1e-6);
}

TEST(ComputeNearestFineTurn, TakesTheNearestStepAndWrapsToZero)
{
	const uint32_t step = 1u << 19;
	EXPECT_EQ(ComputeNearestFineTurn(0), 0u);
	EXPECT_EQ(ComputeNearestFineTurn(5 * step), 5 * step);
	EXPECT_EQ(ComputeNearestFineTurn(5 * step + step / 2 - 1), 5 * step);
	EXPECT_EQ(ComputeNearestFineTurn(5 * step + step / 2), 6 * step);
	EXPECT_EQ(ComputeNearestFineTurn(0xFFFFFFFFu), 0u);
}

// [Doruk-Aksoy] A reversed player's aim is an upright one's mirrored, and a shot drops the bits under a step.
TEST(ComputeNearestFineTurn, AMirroredTurnStaysMirroredOnceTheShotDropsItsLowBits)
{
	for (uint32_t turn : { 1000u, 123456789u, 3000000001u })
	{
		const uint32_t up = ComputeNearestFineTurn(turn), down = ComputeNearestFineTurn(0u - turn);
		EXPECT_EQ((0u - up) >> 19, down >> 19);
		EXPECT_EQ((up >> 19) << 19, up);
	}
}

TEST(ComputeAimPasses, StopsAtAnOrdinaryActor)
{
	EXPECT_FALSE(ComputeAimPasses(AimPassFacts{}));
}

TEST(ComputeAimPasses, LooksPastWhatTheShotFliesThrough)
{
	AimPassFacts facts{};
	facts.shotPassesActors = true;
	EXPECT_TRUE(ComputeAimPasses(facts));
	facts = AimPassFacts{};
	facts.sharedThruBits = true;
	EXPECT_TRUE(ComputeAimPasses(facts));
	facts = AimPassFacts{};
	facts.shooterSpecies = true;
	EXPECT_TRUE(ComputeAimPasses(facts));
	facts = AimPassFacts{};
	facts.untouchableAlly = true;
	EXPECT_TRUE(ComputeAimPasses(facts));
}

TEST(ComputeAimPasses, LooksPastAGhostOnlyForAShotThatPassesGhosts)
{
	AimPassFacts facts{};
	facts.actorIsGhost = true;
	EXPECT_FALSE(ComputeAimPasses(facts));
	facts.shotPassesGhosts = true;
	EXPECT_TRUE(ComputeAimPasses(facts));
	facts.actorIsGhost = false;
	EXPECT_FALSE(ComputeAimPasses(facts));
}

TEST(ComputeAimPasses, LooksPastASpectralActorUnlessTheShotIsSpectral)
{
	AimPassFacts facts{};
	facts.actorIsSpectral = true;
	EXPECT_TRUE(ComputeAimPasses(facts));
	facts.shotIsSpectral = true;
	EXPECT_FALSE(ComputeAimPasses(facts));
}
