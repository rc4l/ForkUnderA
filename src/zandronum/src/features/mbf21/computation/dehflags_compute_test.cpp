// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehflags_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

namespace {
const unsigned kClassic = 0x100, kGrenade = 0x200, kDeh = 0x40000;
const int64_t kOwn = 12345;
}

TEST(DehFlags, ADehackedBounceTakesMbfsFloorFactorFromItsCurrentFlags)
{
	EXPECT_EQ(kOwn, ComputeMbfBounceFactor(false, true, true, true, kOwn));
	EXPECT_EQ(kFracUnit, ComputeMbfBounceFactor(true, true, true, true, kOwn));
	EXPECT_EQ((kFracUnit * 85) / 100, ComputeMbfBounceFactor(true, false, true, true, kOwn));
	EXPECT_EQ((kFracUnit * 70) / 100, ComputeMbfBounceFactor(true, false, true, false, kOwn));
	EXPECT_EQ((kFracUnit * 45) / 100, ComputeMbfBounceFactor(true, false, false, true, kOwn));
}

TEST(DehFlags, ADehackedBounceTakesMbfsWallFactorFromItsCurrentFlags)
{
	EXPECT_EQ(kOwn, ComputeWallBounceFactor(false, true, kOwn));
	EXPECT_EQ(kFracUnit, ComputeWallBounceFactor(true, true, kOwn));
	EXPECT_EQ(kFracUnit / 2, ComputeWallBounceFactor(true, false, kOwn));
}

TEST(DehFlags, OnlyALivingActorWithASeeStateIsSentient)
{
	EXPECT_TRUE(ComputeSentient(1, true));
	EXPECT_FALSE(ComputeSentient(1000, false));
	EXPECT_FALSE(ComputeSentient(0, true));
	EXPECT_FALSE(ComputeSentient(-5, true));
}

TEST(DehFlags, AThinkingFloatingMbfBouncerJumpsAsCanJumpDoes)
{
	EXPECT_TRUE(ComputeCanJump(true, false, false, false));
	EXPECT_TRUE(ComputeCanJump(false, true, true, true));
	EXPECT_FALSE(ComputeCanJump(false, false, true, true));
	EXPECT_FALSE(ComputeCanJump(false, true, false, true));
	EXPECT_FALSE(ComputeCanJump(false, true, true, false));
}

TEST(DehFlags, BouncesMakesAMissileClassicAndAnythingElseAGrenade)
{
	EXPECT_EQ(kClassic | kDeh, ComputeDehBounceFlags(true, kClassic, kGrenade, kDeh));
	EXPECT_EQ(kGrenade | kDeh, ComputeDehBounceFlags(false, kClassic, kGrenade, kDeh));
}

TEST(DehFlags, MissileSwitchesOnlyADehackedBounce)
{
	EXPECT_EQ(kGrenade | kDeh, ComputeDehMissileBounce(kClassic | kDeh, false, kClassic, kGrenade, kDeh));
	EXPECT_EQ(kClassic | kDeh, ComputeDehMissileBounce(kGrenade | kDeh, true, kClassic, kGrenade, kDeh));
	EXPECT_EQ(kClassic, ComputeDehMissileBounce(kClassic, false, kClassic, kGrenade, kDeh));
	EXPECT_EQ(0u, ComputeDehMissileBounce(0, true, kClassic, kGrenade, kDeh));
}

TEST(DehFlags, TheColourBitsCombineAndClearAsUZDoomsHandlers)
{
	// [Doruk-Aksoy] Set 1: 2 or 3 become 3, anything else 1; clear 1: 2 or 3 become 2, anything else 0.
	EXPECT_EQ(1, ComputeDehTranslationLevel(0, 1, true));
	EXPECT_EQ(3, ComputeDehTranslationLevel(2, 1, true));
	EXPECT_EQ(3, ComputeDehTranslationLevel(3, 1, true));
	EXPECT_EQ(2, ComputeDehTranslationLevel(3, 1, false));
	EXPECT_EQ(2, ComputeDehTranslationLevel(2, 1, false));
	EXPECT_EQ(0, ComputeDehTranslationLevel(1, 1, false));
	EXPECT_EQ(2, ComputeDehTranslationLevel(0, 2, true));
	EXPECT_EQ(3, ComputeDehTranslationLevel(1, 2, true));
	EXPECT_EQ(1, ComputeDehTranslationLevel(3, 2, false));
	EXPECT_EQ(0, ComputeDehTranslationLevel(2, 2, false));
}
