// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/checks_compute.h"

namespace zx { namespace decorateuzdoom {

bool ComputeInventoryReached(int have, int maxAmount, int want)
{
	return want > 0 ? have >= want : have >= maxAmount;
}

double ComputeAccuracyFactor(int accuracy)
{
	int shift = accuracy * 5 / 100;
	if (shift < 0)
		shift = 0;
	else if (shift > 30)
		shift = 30;
	return 1.0 / (1 << shift);
}

int ComputeAge(int totalTime, int spawnTime)
{
	return totalTime - spawnTime;
}

int ComputeLevelSpawnTime(int spawnTime, int totalTime, int levelTime)
{
	return spawnTime - totalTime + levelTime;
}

bool ComputeIsFrozen(bool noTimeFreeze, bool levelFrozen, bool isPlayer, bool playerHasTimeFreezer, bool playerSpectating)
{
	return !noTimeFreeze && levelFrozen && (!isPlayer || (!playerHasTimeFreezer && !playerSpectating));
}

bool ComputeIsLocalView(bool cameraIsSelf, bool consoleMoIsSelf, bool hasCamera, bool cameraIsPlayer, bool cameraIsMonster)
{
	if (cameraIsSelf)
		return true;
	if (!consoleMoIsSelf || !hasCamera)
		return false;
	return !cameraIsPlayer && !cameraIsMonster;
}

}} // namespace zx::decorateuzdoom
