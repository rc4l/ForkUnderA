// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_MOVEMENTFLAGS_COMPUTE_H
#define ZX_MOVEMENTFLAGS_COMPUTE_H

// [Doruk-Aksoy] What UZDoom's FALLDAMAGE, NOFRICTION and ISPUFF flags change in the playsim's decisions.
namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Whether a monster's hard landing hurts it: the map's monster falling damage or its own +FALLDAMAGE, as uzdoom@e74b9f19.
bool ComputeMonsterFallsHurt(bool levelMonsterFallingDamage, bool fallDamageFlag);

// [Doruk-Aksoy] Whether a move is held to the speed cap: wall running, or water and crouching unless +NOFRICTION, as uzdoom@d2d684a3.
bool ComputeMoveSpeedCapped(bool wallRunPlayer, bool inWater, bool crouching, bool noFriction);

// [Doruk-Aksoy] Whether an inflictor's +SPECTRAL rules decide its damage, which a puff's do not since uzdoom@d61ec172.
bool ComputeSpectralInflictor(bool spectral, bool isPuff);

}} // namespace zx::decorateuzdoom

#endif // ZX_MOVEMENTFLAGS_COMPUTE_H
