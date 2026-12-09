// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_CHECKS_COMPUTE_H
#define ZX_CHECKS_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] inventory_util.zs CheckInventory: held at least want, or full when want is 0 or less.
bool ComputeInventoryReached(int have, int maxAmount, int want);

// [Doruk-Aksoy] actor.zs AccuracyFactor: halved for every 20 points of accuracy, the shift held to 0..30 where ZScript's is undefined.
double ComputeAccuracyFactor(int accuracy);

// [Doruk-Aksoy] actor.zs GetAge: the tics since the actor spawned, counted in the game's total time.
int ComputeAge(int totalTime, int spawnTime);

// [Doruk-Aksoy] actor.zs GetLevelSpawnTime: the level tic the actor spawned on.
int ComputeLevelSpawnTime(int spawnTime, int totalTime, int levelTime);

// [Doruk-Aksoy] isFrozen as our AActor::Tick freezes: a frozen level stops every actor without NOTIMEFREEZE but a player with a time freezer of its own or a spectator.
bool ComputeIsFrozen(bool noTimeFreeze, bool levelFrozen, bool isPlayer, bool playerHasTimeFreezer, bool playerSpectating);

// [Doruk-Aksoy] UZDoom's CheckLocalView: the console player views from the actor, or is the actor viewing from a camera that is neither a player nor a monster.
bool ComputeIsLocalView(bool cameraIsSelf, bool consoleMoIsSelf, bool hasCamera, bool cameraIsPlayer, bool cameraIsMonster);

}} // namespace zx::decorateuzdoom

#endif // ZX_CHECKS_COMPUTE_H
