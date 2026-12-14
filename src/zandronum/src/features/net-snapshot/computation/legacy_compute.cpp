// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "legacy_compute.h"

namespace zx { namespace netsnapshot {

bool ComputeAnimGoesBeforeCarry(bool spawnWentLegacy, bool carried)
{
	return spawnWentLegacy && (carried == false);
}

bool ComputeMirrorCountsTotals(int legacyLevel, int existenceLevel)
{
	return legacyLevel >= existenceLevel;
}

bool ComputeSoundsGoAsEvents(bool soundEvents, bool hasNetID, bool animSuppressed)
{
	return soundEvents && hasNetID && animSuppressed;
}

}} // namespace zx::netsnapshot
