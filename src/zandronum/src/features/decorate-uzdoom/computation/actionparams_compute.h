#pragma once

// [Doruk-Aksoy] The choices UZDoom's newer inventory, damage and monster actions make, apart from the engine.
enum SetInventoryStep
{
	kSetInvUnchanged,
	kSetInvTake,
	kSetInvRaise,
	kSetInvNoneWanted,
	kSetInvGive,
};

// [Doruk-Aksoy] What A_SetInventory does, and the amount it takes, raises to or gives.
struct SetInventoryPlan
{
	SetInventoryStep step;
	int amount;
};

enum RadiusDamageSelfFlagBits
{
	kRdsfBfgDamage = 1,
};

// [Doruk-Aksoy] Whether A_RadiusDamageSelf's target is near enough, and the damage steps left after its distance's share.
struct RadiusDamageSelfSteps
{
	bool inRange;
	int steps;
};

SetInventoryPlan ComputeSetInventory(bool held, int heldAmount, int maxAmount, int amount, bool beyondMax);
RadiusDamageSelfSteps ComputeRadiusDamageSelf(int damage, double targetDistance, double distance);

// [Doruk-Aksoy] The threshold A_SetChaseThreshold stores, a negative one floored at 0.
int ComputeChaseThreshold(int threshold);
