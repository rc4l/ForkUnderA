#include "actionparams_compute.h"

SetInventoryPlan ComputeSetInventory(bool held, int heldAmount, int maxAmount, int amount, bool beyondMax)
{
	if (!held)
		return amount <= 0 ? SetInventoryPlan{ kSetInvNoneWanted, 0 } : SetInventoryPlan{ kSetInvGive, amount };
	if (amount == heldAmount)
		return { kSetInvUnchanged, heldAmount };
	if (amount <= 0)
		return { kSetInvTake, heldAmount };
	if (amount < heldAmount)
		return { kSetInvTake, heldAmount - amount };
	if (beyondMax || amount <= maxAmount)
		return { kSetInvRaise, amount };
	return { kSetInvRaise, maxAmount };
}

RadiusDamageSelfSteps ComputeRadiusDamageSelf(int damage, double targetDistance, double distance)
{
	if (!(targetDistance < distance))
		return { false, 0 };
	return { true, damage - int(damage * targetDistance / distance) };
}

int ComputeChaseThreshold(int threshold)
{
	return threshold >= 0 ? threshold : 0;
}
