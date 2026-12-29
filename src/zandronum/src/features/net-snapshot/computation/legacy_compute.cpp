// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "legacy_compute.h"

namespace zx { namespace netsnapshot {

bool ComputeAnimGoesBeforeCarry(bool spawnWentLegacy, bool carried)
{
	return spawnWentLegacy && (carried == false);
}

bool ComputeSoundsGoAsEvents(bool soundEvents, bool hasNetID, bool animSuppressed)
{
	return soundEvents && hasNetID && animSuppressed;
}

LaunchSound ComputeLaunchSound(bool hasSound, bool atShooter, bool serverPlays, bool serverPlaysLater)
{
	if ((hasSound == false) || serverPlays)
		return LaunchSound::Leave;
	if (atShooter)
		return LaunchSound::OnShooter;
	return serverPlaysLater ? LaunchSound::AtLaunchPoint : LaunchSound::OnMissile;
}

}} // namespace zx::netsnapshot
