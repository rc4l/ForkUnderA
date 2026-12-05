#include "actionparams_compute.h"

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

static void ExpectPlan(SetInventoryPlan plan, SetInventoryStep step, int amount)
{
	EXPECT_EQ(plan.step, step);
	EXPECT_EQ(plan.amount, amount);
}

TEST(ActionParamsCompute, SetInventoryTakesRaisesOrLeavesWhatIsHeld)
{
	ExpectPlan(ComputeSetInventory(true, 5, 10, 5, false), kSetInvUnchanged, 5);
	ExpectPlan(ComputeSetInventory(true, 0, 10, 0, false), kSetInvUnchanged, 0);
	ExpectPlan(ComputeSetInventory(true, 5, 10, 0, false), kSetInvTake, 5);
	ExpectPlan(ComputeSetInventory(true, 5, 10, -3, false), kSetInvTake, 5);
	ExpectPlan(ComputeSetInventory(true, 5, 10, 2, false), kSetInvTake, 3);
	ExpectPlan(ComputeSetInventory(true, 5, 10, 8, false), kSetInvRaise, 8);
	ExpectPlan(ComputeSetInventory(true, 5, 10, 10, false), kSetInvRaise, 10);
	ExpectPlan(ComputeSetInventory(true, 5, 10, 25, false), kSetInvRaise, 10);
	ExpectPlan(ComputeSetInventory(true, 5, 10, 25, true), kSetInvRaise, 25);
	ExpectPlan(ComputeSetInventory(true, 5, 1, 25, false), kSetInvRaise, 1);
}

TEST(ActionParamsCompute, SetInventoryGivesOnlyAPositiveAmountOfWhatIsNotHeld)
{
	ExpectPlan(ComputeSetInventory(false, 0, 10, 0, false), kSetInvNoneWanted, 0);
	ExpectPlan(ComputeSetInventory(false, 0, 10, -4, false), kSetInvNoneWanted, 0);
	ExpectPlan(ComputeSetInventory(false, 0, 10, 25, false), kSetInvGive, 25);
}

TEST(ActionParamsCompute, RadiusDamageSelfFallsOffWithDistanceAndStopsAtTheEdge)
{
	RadiusDamageSelfSteps at = ComputeRadiusDamageSelf(128, 0, 128);
	EXPECT_TRUE(at.inRange);
	EXPECT_EQ(at.steps, 128);
	at = ComputeRadiusDamageSelf(128, 32, 128);
	EXPECT_TRUE(at.inRange);
	EXPECT_EQ(at.steps, 96);
	at = ComputeRadiusDamageSelf(100, 33.5, 100);
	EXPECT_EQ(at.steps, 67);
	EXPECT_FALSE(ComputeRadiusDamageSelf(128, 128, 128).inRange);
	EXPECT_FALSE(ComputeRadiusDamageSelf(128, 200, 128).inRange);
}

TEST(ActionParamsCompute, ChaseThresholdFloorsANegativeOneAtZero)
{
	EXPECT_EQ(ComputeChaseThreshold(40), 40);
	EXPECT_EQ(ComputeChaseThreshold(0), 0);
	EXPECT_EQ(ComputeChaseThreshold(-7), 0);
}

TEST(ActionParamsCompute, FaceMovementDirectionFacesTheVelocityPlusItsOffset)
{
	FaceMovementTurn t = ComputeFaceMovementDirection(0, 0, 0, 8, 0, 10, 0, 0, 0);
	EXPECT_TRUE(t.acts);
	EXPECT_TRUE(t.setAngle);
	EXPECT_NEAR(t.angle, 100, 1e-9);
	EXPECT_TRUE(t.setPitch);
	EXPECT_NEAR(t.pitch, 0, 1e-9);
	FaceMovementTurn climb = ComputeFaceMovementDirection(0, 0, 8, 0, 8, 0, 0, 0, 0);
	EXPECT_NEAR(climb.pitch, -45, 1e-9);
}

TEST(ActionParamsCompute, FaceMovementDirectionTurnsNoFurtherThanItsLimits)
{
	FaceMovementTurn left = ComputeFaceMovementDirection(0, 0, 0, 8, 0, 5, 30, 0, kFmdfNoPitch);
	EXPECT_NEAR(left.angle, 35, 1e-9);
	EXPECT_FALSE(left.setPitch);
	FaceMovementTurn right = ComputeFaceMovementDirection(0, 0, 0, -8, 0, 5, 30, 0, kFmdfNoPitch);
	EXPECT_NEAR(right.angle, -35, 1e-9);
	FaceMovementTurn within = ComputeFaceMovementDirection(80, 0, 0, 8, 0, 0, 30, 0, kFmdfNoPitch);
	EXPECT_NEAR(within.angle, 90, 1e-9);
	FaceMovementTurn farTurn = ComputeFaceMovementDirection(-170, 0, 0, 8, 0, 0, 30, 0, kFmdfNoPitch);
	EXPECT_NEAR(farTurn.angle, -200, 1e-9);
	FaceMovementTurn wrapped = ComputeFaceMovementDirection(350, 0, 8, 0, 0, 0, 0, 0, kFmdfNoPitch);
	EXPECT_NEAR(wrapped.angle, 0, 1e-9);
	// [Doruk-Aksoy] UZDoom's pitch limit steps away from the pitch it would face, in both directions.
	FaceMovementTurn up = ComputeFaceMovementDirection(0, 0, 8, 0, 8, 0, 0, 10, kFmdfNoAngle);
	EXPECT_FALSE(up.setAngle);
	EXPECT_NEAR(up.pitch, 10, 1e-9);
	FaceMovementTurn down = ComputeFaceMovementDirection(0, 0, 8, 0, -8, 0, 0, 10, kFmdfNoAngle);
	EXPECT_NEAR(down.pitch, -10, 1e-9);
	FaceMovementTurn nearTurn = ComputeFaceMovementDirection(0, -40, 8, 0, 8, 0, 0, 10, kFmdfNoAngle);
	EXPECT_NEAR(nearTurn.pitch, -45, 1e-9);
	FaceMovementTurn wrapPitch = ComputeFaceMovementDirection(0, 300, 8, 0, 0, 0, 0, 0, kFmdfNoAngle);
	EXPECT_NEAR(wrapPitch.pitch, 0, 1e-9);
}

TEST(ActionParamsCompute, FaceMovementDirectionLeavesAStillOrFullyBarredActor)
{
	FaceMovementTurn still = ComputeFaceMovementDirection(45, 0, 0, 0, 0, 0, 0, 0, kFmdfNoPitch);
	EXPECT_TRUE(still.acts);
	EXPECT_FALSE(still.setAngle);
	FaceMovementTurn barred = ComputeFaceMovementDirection(45, 0, 8, 0, 0, 0, 0, 0, kFmdfNoPitch | kFmdfNoAngle);
	EXPECT_FALSE(barred.acts);
	EXPECT_FALSE(barred.setAngle);
	EXPECT_FALSE(barred.setPitch);
	FaceMovementTurn backward = ComputeFaceMovementDirection(170, 0, -8, -1, 0, 0, 0, 0, kFmdfNoPitch);
	EXPECT_NEAR(backward.angle, std::atan2(-1.0, -8.0) * 180.0 / 3.14159265358979323846, 1e-9);
}

TEST(ActionParamsCompute, StopSoundsRangeIsEverySlotForZeroesAndSwapsAndClampsTheRest)
{
	SoundSlotRange all = ComputeStopSoundsRange(0, 0);
	EXPECT_EQ(all.first, 0);
	EXPECT_EQ(all.last, 7);
	SoundSlotRange swapped = ComputeStopSoundsRange(5, 2);
	EXPECT_EQ(swapped.first, 2);
	EXPECT_EQ(swapped.last, 5);
	SoundSlotRange wide = ComputeStopSoundsRange(-3, 40);
	EXPECT_EQ(wide.first, 0);
	EXPECT_EQ(wide.last, 7);
	SoundSlotRange past = ComputeStopSoundsRange(9, 12);
	EXPECT_GT(past.first, past.last);
}

TEST(ActionParamsCompute, MugShotReachesAViewerOrEveryoneWhenNoViewIsNeeded)
{
	EXPECT_TRUE(ComputeSetsMugShot(false, false));
	EXPECT_TRUE(ComputeSetsMugShot(true, true));
	EXPECT_FALSE(ComputeSetsMugShot(true, false));
}

TEST(ActionParamsCompute, FlashFaderEndsClearWhenTerminatingAndOnItsSecondAlphaOtherwise)
{
	EXPECT_EQ(ComputeFlashFaderEndAlpha(0.5f, true), 0.f);
	EXPECT_EQ(ComputeFlashFaderEndAlpha(0.5f, false), 0.5f);
}

TEST(ActionParamsCompute, BlendKeepsItsFirstColourOnlyForAFadeOutWithoutASecondColour)
{
	EXPECT_TRUE(ComputeBlendKeepsFirstColor(0, 0.f));
	EXPECT_FALSE(ComputeBlendKeepsFirstColor(0, 0.5f));
	EXPECT_FALSE(ComputeBlendKeepsFirstColor(255, 0.f));
}

TEST(ActionParamsCompute, CopySpriteFrameCopiesTheUnrefusedPartsBetweenTwoDifferentActors)
{
	const SpriteFrameCopy both = ComputeCopySpriteFrame(true, true, false, 0);
	EXPECT_TRUE(both.copies && both.sprite && both.frame);
	const SpriteFrameCopy frameOnly = ComputeCopySpriteFrame(true, true, false, kCpsfNoSprite);
	EXPECT_TRUE(frameOnly.copies && !frameOnly.sprite && frameOnly.frame);
	const SpriteFrameCopy spriteOnly = ComputeCopySpriteFrame(true, true, false, kCpsfNoFrame);
	EXPECT_TRUE(spriteOnly.copies && spriteOnly.sprite && !spriteOnly.frame);
	EXPECT_FALSE(ComputeCopySpriteFrame(true, true, false, kCpsfNoSprite | kCpsfNoFrame).copies);
	EXPECT_FALSE(ComputeCopySpriteFrame(false, true, false, 0).copies);
	EXPECT_FALSE(ComputeCopySpriteFrame(true, false, false, 0).copies);
	EXPECT_FALSE(ComputeCopySpriteFrame(true, true, true, 0).copies);
}

TEST(ActionParamsCompute, ADropTakesOneByDefaultAndNeverMoreThanIsHeld)
{
	EXPECT_EQ(ComputeTossAmount(10, -1), 1);
	EXPECT_EQ(ComputeTossAmount(10, 4), 4);
	EXPECT_EQ(ComputeTossAmount(10, 40), 10);
	EXPECT_EQ(ComputeTossAmount(10, 0), 0);
	EXPECT_EQ(ComputeTossAmount(0, 5), 0);
}

static void ExpectCoin(CoinToss toss, CoinTossKind kind, int taken, int carried)
{
	EXPECT_EQ(toss.kind, kind);
	EXPECT_EQ(toss.taken, taken);
	EXPECT_EQ(toss.carried, carried);
}

TEST(ActionParamsCompute, ACoinDropTakesTheLargestPieceByDefault)
{
	ExpectCoin(ComputeCoinToss(80, -1, false), kCoinTossGold50, 50, 50);
	ExpectCoin(ComputeCoinToss(30, -1, false), kCoinTossGold25, 25, 0);
	ExpectCoin(ComputeCoinToss(12, -1, false), kCoinTossGold10, 10, 0);
	ExpectCoin(ComputeCoinToss(5, -1, false), kCoinTossCoin, 1, 0);
	ExpectCoin(ComputeCoinToss(1, -1, false), kCoinTossSelf, 1, 0);
	ExpectCoin(ComputeCoinToss(1, -1, true), kCoinTossCoin, 1, 0);
	ExpectCoin(ComputeCoinToss(0, -1, false), kCoinTossNone, 0, 0);
	ExpectCoin(ComputeCoinToss(9, 0, false), kCoinTossNone, 0, 0);
}

TEST(ActionParamsCompute, ACoinDropOfAnAmountRoundsToUZDoomsPiecesButNeverMintsCoins)
{
	ExpectCoin(ComputeCoinToss(100, 40, false), kCoinTossGold50, 40, 40);
	ExpectCoin(ComputeCoinToss(100, 400, false), kCoinTossGold50, 100, 100);
	ExpectCoin(ComputeCoinToss(100, 12, false), kCoinTossGold25, 25, 0);   // [Doruk-Aksoy] UZDoom's whole piece
	ExpectCoin(ComputeCoinToss(20, 15, false), kCoinTossGold10, 10, 0);
	ExpectCoin(ComputeCoinToss(8, 5, false), kCoinTossCoin, 1, 0);
}

// [Doruk-Aksoy] A player's pitch is always kept within its limits, another actor's only under SPF_FORCECLAMP.
TEST(ActionParams, SetPitchClampsPlayersAndForcedOnes)
{
	EXPECT_EQ(ComputeSetPitchClamp(500, true, 0, -100, 100), 100);
	EXPECT_EQ(ComputeSetPitchClamp(-500, false, kSpfForceClamp, -100, 100), -100);
	EXPECT_EQ(ComputeSetPitchClamp(500, false, kSpfInterpolate, -100, 100), 500);
	EXPECT_EQ(ComputeSetPitchClamp(50, true, 0, -100, 100), 50);
}

// [Doruk-Aksoy] A rate becomes the engine's 128-normal pitch, never 0 and never past the wire's short.
TEST(ActionParams, ChannelPitchScalesARate)
{
	EXPECT_EQ(ComputeChannelPitch(1.f), 128);
	EXPECT_EQ(ComputeChannelPitch(0.5f), 64);
	EXPECT_EQ(ComputeChannelPitch(2.25f), 288);
	EXPECT_EQ(ComputeChannelPitch(0.f), 1);
	EXPECT_EQ(ComputeChannelPitch(-3.f), 1);
	EXPECT_EQ(ComputeChannelPitch(NAN), 1);
	EXPECT_EQ(ComputeChannelPitch(1000.f), 32767);
}

// [Doruk-Aksoy] A_StartSound leaves a sound its own pitch for a rate of 0 or less.
TEST(ActionParams, StartSoundPitchKeepsTheSoundsOwnForNone)
{
	EXPECT_EQ(ComputeStartSoundPitch(0.f), -1);
	EXPECT_EQ(ComputeStartSoundPitch(-1.f), -1);
	EXPECT_EQ(ComputeStartSoundPitch(1.5f), 192);
}

TEST(ActionParams, ChannelPitchFromWireNeverReachesZero)
{
	EXPECT_EQ(ComputeChannelPitchFromWire(0), 1);
	EXPECT_EQ(ComputeChannelPitchFromWire(-32768), 1);
	EXPECT_EQ(ComputeChannelPitchFromWire(64), 64);
	EXPECT_EQ(ComputeChannelPitchFromWire(40000), 32767);
}

TEST(ActionParams, StartTimeFromWireDropsHostileValues)
{
	EXPECT_EQ(ComputeStartTimeFromWire(-1.f), 0.f);
	EXPECT_EQ(ComputeStartTimeFromWire(std::nanf("")), 0.f);
	EXPECT_EQ(ComputeStartTimeFromWire(0.5f), 0.5f);
	EXPECT_EQ(ComputeStartTimeFromWire(std::numeric_limits<float>::infinity()), 86400.f);
}
