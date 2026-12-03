#include "actionparams_compute.h"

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
