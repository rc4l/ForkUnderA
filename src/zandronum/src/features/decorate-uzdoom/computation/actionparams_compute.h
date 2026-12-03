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

enum FaceMovementFlagBits
{
	kFmdfNoPitch = 1,
	kFmdfInterpolate = 2,
	kFmdfNoAngle = 4,
};

// [Doruk-Aksoy] What A_FaceMovementDirection turns to, in degrees: whether it acts, and each of angle and pitch it sets.
struct FaceMovementTurn
{
	bool acts;
	bool setAngle;
	double angle;
	bool setPitch;
	double pitch;
};

// [Doruk-Aksoy] UZDoom's A_FaceMovementDirection on an actor facing angle and pitch moving by vel, each turn bounded by its limit when above 0.
FaceMovementTurn ComputeFaceMovementDirection(double angle, double pitch, double velX, double velY, double velZ, double offset, double angleLimit,
	double pitchLimit, int flags);
