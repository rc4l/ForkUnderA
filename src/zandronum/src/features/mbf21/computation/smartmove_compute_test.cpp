// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/smartmove_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx::mbf21;

namespace {

HazardSector Ceiling(int direction) { return { true, direction, false, false, false }; }
HazardSector Floor(bool reaches, bool hurts) { return { false, 0, true, reaches, hurts }; }
HazardSector Plain() { return { false, 0, false, false, false }; }

// [Doruk-Aksoy] Counts each roll and check the turn decision calls, returning the given values.
struct Calls
{
	int liftRoll = 0, stillOnLift = 0, underNow = 0, crushRoll = 0;
	int liftValue = 0, crushValue = 0, underValue = 0;
	bool stillValue = false;

	SmartTurn Turns(bool stays, bool avoids, int underBefore)
	{
		return ComputeSmartMoveTurns(stays, avoids, underBefore,
			[this] { liftRoll++; return liftValue; },
			[this] { stillOnLift++; return stillValue; },
			[this] { underNow++; return underValue; },
			[this] { crushRoll++; return crushValue; });
	}
};

} // namespace

TEST(SmartMove, EitherTheActorsFlagOrTheLevelsCompatBitEnablesIt)
{
	EXPECT_FALSE(ComputeSmartMoveEnabled(false, false));
	EXPECT_TRUE(ComputeSmartMoveEnabled(true, false));
	EXPECT_TRUE(ComputeSmartMoveEnabled(false, true));
}

TEST(SmartMove, CeilingMoversOrTheirDirectionsTogether)
{
	EXPECT_EQ(0, ComputeUnderDamage(nullptr, 0));
	std::vector<HazardSector> s = { Plain(), Ceiling(1) };
	EXPECT_EQ(1, ComputeUnderDamage(s.data(), int(s.size())));
	s.push_back(Ceiling(-1));
	EXPECT_EQ(-1, ComputeUnderDamage(s.data(), int(s.size())));
	s = { Ceiling(0) };
	EXPECT_EQ(0, ComputeUnderDamage(s.data(), int(s.size())));
}

TEST(SmartMove, AReachableHurtingFloorDecidesAloneAsUZDoomsDoes)
{
	std::vector<HazardSector> s = { Ceiling(1), Floor(true, true), Ceiling(-1) };
	EXPECT_EQ(-1, ComputeUnderDamage(s.data(), int(s.size())));
	// [Doruk-Aksoy] A floor that spares monsters ends the check at zero, the crusher before it forgotten.
	s = { Ceiling(1), Floor(true, false), Ceiling(-1) };
	EXPECT_EQ(0, ComputeUnderDamage(s.data(), int(s.size())));
	// [Doruk-Aksoy] One the actor floats above is no hazard.
	s = { Floor(false, true), Ceiling(1) };
	EXPECT_EQ(1, ComputeUnderDamage(s.data(), int(s.size())));
	HazardSector spared = { false, 0, false, true, true };
	EXPECT_EQ(0, ComputeUnderDamage(&spared, 1));
}

TEST(SmartMove, RepeatableLiftSpecialsMarkTheirSectors)
{
	for (int special : { kPlatDownWaitUpStay, kPlatUpWaitDownStay, kPlatUpNearestWaitDownStay, kPlatDownWaitUpStayLip })
	{
		EXPECT_TRUE(ComputeMarksLift(special, 0, true)) << special;
		EXPECT_FALSE(ComputeMarksLift(special, 0, false)) << special;
	}
	EXPECT_TRUE(ComputeMarksLift(kGenericLift, 1, true));
	EXPECT_FALSE(ComputeMarksLift(kGenericLift, 1, false));
	EXPECT_FALSE(ComputeMarksLift(kGenericLift, 2, true));
	EXPECT_FALSE(ComputeMarksLift(70, 0, true));
}

TEST(SmartMove, TagsMatchByFirstTagOrBySectorWhenUntagged)
{
	EXPECT_TRUE(ComputeSameLiftTag(true, true, false, 5, 5));
	EXPECT_FALSE(ComputeSameLiftTag(true, true, true, 5, 6));
	EXPECT_TRUE(ComputeSameLiftTag(false, true, true, 0, 6));
	EXPECT_FALSE(ComputeSameLiftTag(true, false, false, 5, 0));
}

TEST(SmartMove, StaysOnALiftOnlyWithEveryCondition)
{
	EXPECT_TRUE(ComputeStaysOnLift(true, true, true, true));
	EXPECT_FALSE(ComputeStaysOnLift(false, true, true, true));
	EXPECT_FALSE(ComputeStaysOnLift(true, false, true, true));
	EXPECT_FALSE(ComputeStaysOnLift(true, true, false, true));
	EXPECT_FALSE(ComputeStaysOnLift(true, true, true, false));
}

TEST(SmartMove, LeavingTheLiftTurnsMostOfTheTimeAndRollsOnlyOnALift)
{
	Calls c;
	EXPECT_EQ(kTurnNone, c.Turns(false, false, 0));
	EXPECT_EQ(0, c.liftRoll);

	c.liftValue = 229;
	EXPECT_EQ(kTurnLift, c.Turns(true, false, 0));
	EXPECT_EQ(1, c.liftRoll);
	EXPECT_EQ(1, c.stillOnLift);

	c.stillValue = true;
	EXPECT_EQ(kTurnNone, c.Turns(true, false, 0));
	c.stillValue = false;
	c.liftValue = 230;
	EXPECT_EQ(kTurnNone, c.Turns(true, false, 0));
	EXPECT_EQ(2, c.stillOnLift);
}

TEST(SmartMove, SteppingIntoAHazardTurnsAndRollsOnlyForAModerateOne)
{
	Calls c;
	c.underValue = -1;
	EXPECT_EQ(kTurnNone, c.Turns(false, true, 1));
	EXPECT_EQ(0, c.underNow);

	EXPECT_EQ(kTurnHazard, c.Turns(false, true, 0));
	EXPECT_EQ(0, c.crushRoll);

	c.underValue = 1;
	c.crushValue = 199;
	EXPECT_EQ(kTurnHazard, c.Turns(false, true, 0));
	c.crushValue = 200;
	EXPECT_EQ(kTurnNone, c.Turns(false, true, 0));
	EXPECT_EQ(2, c.crushRoll);

	c.underValue = 0;
	EXPECT_EQ(kTurnNone, c.Turns(false, true, 0));
	EXPECT_EQ(2, c.crushRoll);
	EXPECT_EQ(kTurnNone, c.Turns(false, false, 0));
	EXPECT_EQ(4, c.underNow);
}

TEST(SmartMove, ALiftThatHoldsFallsThroughToTheHazardCheck)
{
	Calls c;
	c.liftValue = 255;
	c.underValue = -1;
	EXPECT_EQ(kTurnHazard, c.Turns(true, true, 0));
	EXPECT_EQ(1, c.liftRoll);
	EXPECT_EQ(1, c.underNow);
}
