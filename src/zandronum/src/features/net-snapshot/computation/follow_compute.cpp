// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "follow_compute.h"
#include <cmath>

namespace zx { namespace netsnapshot {

int ComputeLegacyLife(bool legacyCorpse, bool wireCorpse)
{
	if (wireCorpse == legacyCorpse) return kSnapLifeSame;
	return wireCorpse ? kSnapLifeDied : kSnapLifeRaised;
}

int ComputeLegacyDeathHealth(int health) { return (health > 0) ? 0 : health; }

bool ComputeLeaveDestroysLegacy(bool isInventory) { return !isInventory; }

bool ComputeMirrorMayCollide(bool legacyHidden) { return !legacyHidden; }

bool ComputeReadsPlayerMirror(int level, int existence, bool hasMirror)
{
	return hasMirror && (level >= existence);
}

bool ComputeMirrorLinked(bool standsIn, bool classLinks, bool solid)
{
	return standsIn ? classLinks : solid;
}

uint32_t ComputeMirrorLifeFlags(uint32_t flags, uint32_t classFlags, uint32_t life, bool cleared)
{
	return (flags & ~life) | (cleared ? 0 : (classFlags & life));
}

bool ComputeMirrorHidden(bool hidden, SnapHideEvent event, bool present)
{
	switch (event)
	{
	case SNAPHIDE_REMOVED_BY_SCRIPT:
		return hidden || present;
	case SNAPHIDE_LEFT:
		return false;
	case SNAPHIDE_ENTERED:
		// A re-sent enter for a present id is the same entity, so its mark stands.
		return present ? hidden : false;
	}
	return hidden;
}

uint32_t ComputeMirrorCarriedFlag(uint32_t flags, uint32_t flag, bool carried, bool set)
{
	if (carried == false)
		return flags;
	return set ? (flags | flag) : (flags & ~flag);
}

bool ComputeMirrorFloorScan(bool walker, int64_t z, int64_t centreFloor, int64_t unit)
{
	return walker && (z > centreFloor + unit);
}

SnapTrailAim ComputeTrailFallback(bool mirrorAction, bool missile, int need, bool hasTarget,
	int64_t velx, int64_t vely, int64_t velz, int64_t reach)
{
	SnapTrailAim aim = { false, 0, 0, 0 };
	if ((mirrorAction == false) || (missile == false) || (need != SNAP_AIM_TARGET) || hasTarget)
		return aim;
	// [Kaori-Chani] A still missile has no back, and a zero vector gives P_SpawnMissileXYZ a NaN.
	const double len = std::sqrt((double)velx * velx + (double)vely * vely + (double)velz * velz);
	if (len == 0.0)
		return aim;
	const double k = -(double)reach / len;
	aim.use = true;
	aim.dx = (int64_t)std::llround(velx * k);
	aim.dy = (int64_t)std::llround(vely * k);
	aim.dz = (int64_t)std::llround(velz * k);
	return aim;
}

int ComputeCombinedAimNeed(int a, int b)
{
	return (a > b) ? a : b;
}

int ComputeAimNeed(bool flagsKnown, int aimMode, bool ptrKnown, int ptr)
{
	if (flagsKnown == false)
		return SNAP_AIM_UNKNOWN;
	if (aimMode == 2)
		return SNAP_AIM_NONE;
	if (ptrKnown == false)
		return SNAP_AIM_UNKNOWN;
	const unsigned int p = (unsigned int)ptr;
	if (p == 0)
		return SNAP_AIM_NONE;
	if ((p & (p - 1)) != 0)
		return SNAP_AIM_UNKNOWN;
	if ((p == SNAP_AAPTR_NULL) || ((p & SNAP_AAPTR_PLAYERS) != 0))
		return SNAP_AIM_NONE;
	if (p == SNAP_AAPTR_TARGET)
		return SNAP_AIM_TARGET;
	if ((p == SNAP_AAPTR_MASTER) || (p == SNAP_AAPTR_TRACER) || (p == SNAP_AAPTR_FRIENDPLAYER))
		return SNAP_AIM_NEVER;
	return SNAP_AIM_UNKNOWN;
}

bool ComputeMissilePassesCopy(bool targetIsMirror, bool thingHidden, bool thingIsTargetsCopy,
	bool hitsOwner)
{
	return targetIsMirror && thingHidden && thingIsTargetsCopy && (hitsOwner == false);
}

bool ComputeRemakesMirror(bool wantKnown, unsigned int mirrorClass, unsigned int wantClass) { return wantKnown && (mirrorClass != wantClass); }

uint32_t ComputeLegacyDeathFlags(uint32_t flags, uint32_t corpse, uint32_t cleared) { return (flags | corpse) & ~cleared; }

uint32_t ComputeLegacyRaisedFlags(uint32_t flags, uint32_t classFlags, uint32_t corpse, uint32_t restored)
{
	return (flags & ~corpse & ~restored) | (classFlags & restored);
}

uint32_t ComputeMirrorRenderWord(uint32_t mirrorWord, uint32_t legacyWord, uint32_t kept)
{
	return (legacyWord & ~kept) | (mirrorWord & kept);
}

unsigned ComputeMirrorLooksToTake(bool taken, const SnapMirrorLooks& was, const SnapMirrorLooks& now)
{
	if (taken == false)
		return kSnapTakeTranslation | kSnapTakeStyle | kSnapTakeAlpha;
	return ((was.translation != now.translation) ? kSnapTakeTranslation : 0u)
		| ((was.style != now.style) ? kSnapTakeStyle : 0u)
		| ((was.alpha != now.alpha) ? kSnapTakeAlpha : 0u);
}

}} // namespace zx::netsnapshot
