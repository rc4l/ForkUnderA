// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "census_compute.h"

namespace zx { namespace netsnapshot {

SnapCensusAbsence ComputeCensusAbsence(bool spectatorPawn, bool ownedInventory, bool hiddenInsteadOfDestroyed)
{
	if (spectatorPawn)
		return SNAPCENSUS_SPECTATOR;
	if (ownedInventory)
		return SNAPCENSUS_OWNED;
	// [Doruk-Aksoy] Survival and invasion hide a level actor whose states end, in a state of AInventory's no other class can encode, so a mirror held its last frame for good.
	if (hiddenInsteadOfDestroyed)
		return SNAPCENSUS_HIDDEN;
	return SNAPCENSUS_PRESENT;
}

}} // namespace zx::netsnapshot
