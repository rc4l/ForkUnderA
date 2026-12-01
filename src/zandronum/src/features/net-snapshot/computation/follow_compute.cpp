// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "follow_compute.h"

namespace zx { namespace netsnapshot {

int ComputeLegacyLife(bool legacyCorpse, bool wireCorpse)
{
	if (wireCorpse == legacyCorpse) return kSnapLifeSame;
	return wireCorpse ? kSnapLifeDied : kSnapLifeRaised;
}

int ComputeLegacyDeathHealth(int health) { return (health > 0) ? 0 : health; }

bool ComputeLeaveDestroysLegacy(bool isInventory) { return !isInventory; }

bool ComputeMirrorMayCollide(bool legacyHidden) { return !legacyHidden; }

bool ComputeMirrorLinked(bool linkRule, bool standsIn, bool classLinks, bool solid)
{
	return (linkRule && standsIn) ? classLinks : solid;
}

uint32_t ComputeMirrorLifeFlags(uint32_t flags, uint32_t classFlags, uint32_t life, bool cleared)
{
	return (flags & ~life) | (cleared ? 0 : (classFlags & life));
}

bool ComputeMirrorFloorScan(bool walker, int64_t z, int64_t centreFloor, int64_t unit)
{
	return walker && (z > centreFloor + unit);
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

}} // namespace zx::netsnapshot
