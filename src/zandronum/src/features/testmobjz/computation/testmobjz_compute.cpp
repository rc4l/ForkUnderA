// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/testmobjz/computation/testmobjz_compute.h"

namespace zx { namespace testmobjz {

int64_t ComputeProjectileClipHeight(int64_t passHeight, int64_t attackHeight, int64_t height, bool missileClip)
{
	if (passHeight > 0) return attackHeight;
	if (passHeight < 0 && missileClip) return -passHeight;
	return height;
}

bool ComputeMissilePassesThing(const FMissileThing &m)
{
	if (m.nonShootable || m.ghostPassed || m.shooterSpecies || m.thruReflect) return true;
	if (m.isShooter ? !m.hitOwner : m.allyPassed) return true;
	// [MGOOOOOO] Under it too, where a clip height counted down from a reversed player's top leaves its body.
	if (m.missileZ > m.thingZ + m.clipHeight || m.missileTop < m.thingZ) return true;
	return m.ripsThrough;
}

}} // namespace zx::testmobjz
