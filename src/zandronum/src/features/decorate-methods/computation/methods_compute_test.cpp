// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methods_compute.h"

#include <climits>

#include <gtest/gtest.h>

using namespace zx::decoratemethods;

TEST(DecorateMethodsFov, NoFovKeepsEverything)
{
	EXPECT_TRUE(ComputeInFov(180, 0, 0));
	EXPECT_TRUE(ComputeInFov(180, 0, -5));
}

TEST(DecorateMethodsFov, KeepsWithinTheFovEitherWay)
{
	EXPECT_TRUE(ComputeInFov(30, 0, 30));
	EXPECT_TRUE(ComputeInFov(-30, 0, 30));
	EXPECT_FALSE(ComputeInFov(31, 0, 30));
	EXPECT_FALSE(ComputeInFov(-31, 0, 30));
}

TEST(DecorateMethodsFov, WrapsAroundTheCircle)
{
	EXPECT_TRUE(ComputeInFov(350, 10, 30)) << "20 degrees apart across 0";
	EXPECT_TRUE(ComputeInFov(10, 350, 30));
	EXPECT_TRUE(ComputeInFov(190, 0, 170)) << "190 is 170 the other way";
	EXPECT_FALSE(ComputeInFov(190, 0, 169));
	EXPECT_TRUE(ComputeInFov(-190, 0, 170));
}

TEST(DecorateMethodsFront, FacingNorthKeepsWhatIsAhead)
{
	EXPECT_TRUE(ComputeRoughFrontKeeps(0, 100, 90));
	EXPECT_FALSE(ComputeRoughFrontKeeps(0, -100, 90));
}

TEST(DecorateMethodsFront, FacingEastKeepsWhatUZDoomsLineKeeps)
{
	// [Doruk-Aksoy] UZDoom's line (-sin, -cos) keeps what is behind an east-facing searcher, which ours keeps alike.
	EXPECT_FALSE(ComputeRoughFrontKeeps(100, 0, 0));
	EXPECT_TRUE(ComputeRoughFrontKeeps(-100, 0, 0));
	EXPECT_TRUE(ComputeRoughFrontKeeps(0, 0, 0)) << "on the line";
}

TEST(DecorateMethodsQueries, PitchFromVelIsPositiveDownward)
{
	EXPECT_NEAR(45, ComputePitchFromVel(1, 0, -1), 1e-9);
	EXPECT_NEAR(-45, ComputePitchFromVel(0, 3, 3), 1e-9);
	EXPECT_NEAR(0, ComputePitchFromVel(5, 0, 0), 1e-9);
	EXPECT_NEAR(-90, ComputePitchFromVel(0, 0, 2), 1e-9) << "straight up";
}

TEST(DecorateMethodsQueries, TicsToSecondsCountsWholeSeconds)
{
	EXPECT_EQ(2, ComputeTicsToSeconds(70));
	EXPECT_EQ(0, ComputeTicsToSeconds(34));
	EXPECT_EQ(1, ComputeTicsToSeconds(69));
	EXPECT_EQ(-1, ComputeTicsToSeconds(-35));
}

TEST(DecorateMethodsQueries, BamWrapsAsUZDoomsIntHoldsIt)
{
	EXPECT_EQ(1073741824, ComputeBam(90));
	EXPECT_EQ(INT_MIN, ComputeBam(180)) << "UZDoom gives -2147483648";
	EXPECT_EQ(-1073741824, ComputeBam(-90));
	EXPECT_EQ(-1073741824, ComputeBam(270));
	EXPECT_EQ(0, ComputeBam(360));
	EXPECT_EQ(11930465, ComputeBam(1)) << "rounded";
}

TEST(DecorateMethodsQueries, MorphTicsCountDownToTheUnmorph)
{
	EXPECT_EQ(300, ComputeMorphTics(400, 100));
	EXPECT_EQ(0, ComputeMorphTics(100, 400)) << "past due";
	EXPECT_EQ(0, ComputeMorphTics(0, 400)) << "never morphed";
	EXPECT_EQ(-5, ComputeMorphTics(-5, 400)) << "given back as it is";
}

TEST(DecorateMethodsQueries, DeathHeightPrefersBurnThenDeathThenAQuarter)
{
	EXPECT_DOUBLE_EQ(14, ComputeDeathHeight(56, false, -1, -1));
	EXPECT_DOUBLE_EQ(20, ComputeDeathHeight(56, false, 8, 20)) << "burn height only for fire";
	EXPECT_DOUBLE_EQ(8, ComputeDeathHeight(56, true, 8, 20));
	EXPECT_DOUBLE_EQ(20, ComputeDeathHeight(56, true, -1, 20)) << "no burn height";
	EXPECT_DOUBLE_EQ(0, ComputeDeathHeight(56, false, -1, 0));
}

TEST(DecorateMethodsQueries, CameraHeightIsHalfTheHeightWhenTheClassGivesNone)
{
	EXPECT_DOUBLE_EQ(28, ComputeCameraHeight(double(INT_MIN), 56));
	EXPECT_DOUBLE_EQ(40, ComputeCameraHeight(40, 56));
	EXPECT_DOUBLE_EQ(0, ComputeCameraHeight(0, 56));
}

TEST(DecorateMethodsQueries, SkillPropertyIndexMapsWithinTheTable)
{
	const int ours[] = { 7, -1, 3 };
	EXPECT_EQ(7, ComputeSkillPropertyIndex(0, ours, 3));
	EXPECT_EQ(-1, ComputeSkillPropertyIndex(1, ours, 3)) << "one ours lacks";
	EXPECT_EQ(3, ComputeSkillPropertyIndex(2, ours, 3));
	EXPECT_EQ(-1, ComputeSkillPropertyIndex(3, ours, 3));
	EXPECT_EQ(-1, ComputeSkillPropertyIndex(-1, ours, 3));
}

TEST(DecorateMethodsQueries, ApplyFactorsTakesTheTypeThenNone)
{
	const double half = 0.5, twice = 2, below = -1;
	EXPECT_EQ(5, ComputeApplyFactors(10, &half, &twice));
	EXPECT_EQ(20, ComputeApplyFactors(10, nullptr, &twice)) << "the None factor";
	EXPECT_EQ(10, ComputeApplyFactors(10, nullptr, nullptr));
	EXPECT_EQ(10, ComputeApplyFactors(10, &below, &twice)) << "a factor below 0 leaves it";
	EXPECT_EQ(3, ComputeApplyFactors(7, &half, nullptr)) << "truncated";
}

TEST(DecorateMethodsInventory, ChangeSideRunsOwnWeaponsOnTheClientSendingNothing)
{
	const ChangeSide weapon = ComputeChangeSide(true, true);
	EXPECT_TRUE(weapon.runs);
	EXPECT_FALSE(weapon.sends);
	const ChangeSide client = ComputeChangeSide(false, true);
	EXPECT_FALSE(client.runs);
	const ChangeSide server = ComputeChangeSide(false, false);
	EXPECT_TRUE(server.runs);
	EXPECT_TRUE(server.sends);
}

TEST(DecorateMethodsInventory, GiveAmountCapsOnlyTheCheat)
{
	EXPECT_EQ(ComputeGiveAmount(false, 500, 200), 500);
	EXPECT_EQ(ComputeGiveAmount(true, 500, 200), 200);
	EXPECT_EQ(ComputeGiveAmount(true, 50, 200), 50);
}

TEST(DecorateMethodsInventory, TakeSparesOnlyInfiniteAmmoAskedFor)
{
	EXPECT_TRUE(ComputeTakeSpares(true, true, true));
	EXPECT_FALSE(ComputeTakeSpares(false, true, true));
	EXPECT_FALSE(ComputeTakeSpares(true, false, true));
	EXPECT_FALSE(ComputeTakeSpares(true, true, false));
}

TEST(DecorateMethodsInventory, TakeResultIsDecoratesAlone)
{
	EXPECT_TRUE(ComputeTakeResult(true, false, 3));
	EXPECT_FALSE(ComputeTakeResult(false, false, 3));
	EXPECT_FALSE(ComputeTakeResult(true, true, 3));
	EXPECT_FALSE(ComputeTakeResult(true, false, 0));
}

TEST(DecorateMethodsLateClasses, VerdictWarnsUnknownAndRejectsTheWrongKind)
{
	EXPECT_EQ(ComputeLateClassVerdict(true, true), kLateKnown);
	EXPECT_EQ(ComputeLateClassVerdict(true, false), kLateIncompatible);
	EXPECT_EQ(ComputeLateClassVerdict(false, false), kLateUnknown);
}

TEST(DecorateMethodsActorData, BenchDividesItsTimeByItsCalls)
{
	EXPECT_DOUBLE_EQ(ComputeNsPerCall(5000, 1000), 5);
	EXPECT_DOUBLE_EQ(ComputeNsPerCall(5000, 0), 0);
}
