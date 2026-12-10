// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "census_compute.h"

namespace zx { namespace netsnapshot {

SnapCensusAbsence ComputeCensusAbsence(bool spectatorPawn, bool ownedInventory,
	bool hiddenInsteadOfDestroyed, bool clientSpawnedMapThing)
{
	if (spectatorPawn)
		return SNAPCENSUS_SPECTATOR;
	if (ownedInventory)
		return SNAPCENSUS_OWNED;
	// [Doruk-Aksoy] Survival and invasion hide a level actor whose states end, in a state of AInventory's no other class can encode, so a mirror held its last frame for good.
	if (hiddenInsteadOfDestroyed)
		return SNAPCENSUS_HIDDEN;
	// [Kaori-Chani] Its mirror would stand beside the client's own copy and run BeginPlay again.
	if (clientSpawnedMapThing)
		return SNAPCENSUS_CLIENTSPAWNED;
	return SNAPCENSUS_PRESENT;
}

unsigned int ComputeEnterShooter(bool entering, bool hasTarget, unsigned int kept,
	unsigned int found)
{
	if (entering)
		return found;
	return hasTarget ? kept : 0u;
}

unsigned int ComputeGhostShooter(unsigned int enterShooter, bool told, unsigned int toldShooter)
{
	return told ? toldShooter : enterShooter;
}

}} // namespace zx::netsnapshot
