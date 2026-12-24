// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehflags_compute.h"

namespace zx { namespace mbf21 {

int64_t ComputeMbfBounceFactor(bool dehBounce, bool noGravity, bool floats, bool dropOff, int64_t own)
{
	if (!dehBounce)
		return own;
	if (noGravity)
		return kMbfBounceNoGravity;
	if (floats)
		return dropOff ? kMbfBounceFloatDropoff : kMbfBounceFloat;
	return kMbfBounceDefault;
}

int64_t ComputeWallBounceFactor(bool dehBounce, bool noGravity, int64_t own)
{
	if (!dehBounce)
		return own;
	return noGravity ? kMbfBounceNoGravity : kMbfBounceWall;
}

bool ComputeSentient(int health, bool hasSeeState)
{
	return health > 0 && hasSeeState;
}

bool ComputeCanJump(bool canJump, bool mbfBounce, bool sentient, bool floats)
{
	return canJump || (mbfBounce && sentient && floats);
}

unsigned ComputeDehBounceFlags(bool missile, unsigned classic, unsigned grenade, unsigned dehBit)
{
	return (missile ? classic : grenade) | dehBit;
}

unsigned ComputeDehMissileBounce(unsigned bounceFlags, bool missile, unsigned classic, unsigned grenade, unsigned dehBit)
{
	if (!(bounceFlags & dehBit))
		return bounceFlags;
	return ComputeDehBounceFlags(missile, classic, grenade, dehBit);
}

int ComputeDehTranslationLevel(int level, int bit, bool set)
{
	return set ? (level | bit) : (level & ~bit);
}

}} // namespace zx::mbf21
