// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

// [Doruk-Aksoy] sv_accuratecrosshair: a player's shots land where the crosshair points (see README.md).
#ifndef ZX_ACCURATEAIM_H
#define ZX_ACCURATEAIM_H

#include "m_fixed.h"
#include "tables.h"

#include <cstdint>

class AActor;

namespace zx { namespace accurateaim {

// [Doruk-Aksoy] Whether this actor's shots are to land where its crosshair points: a player's, under sv_accuratecrosshair.
bool Active(const AActor *source);

// [Doruk-Aksoy] The height an actor's hitscans and autoaim start from, this far over the usual one: the eye when Active, else P_RailShootZ's.
fixed_t HitscanZ(const AActor *source, fixed_t offset = 0);

// [Doruk-Aksoy] An aim in the engine's units, its pitch positive down as an actor's is.
struct Aim
{
	angle_t angle;
	angle_t pitch;
};

// [Doruk-Aksoy] Whether the shot flies through an actor its sight line met.
typedef bool (*PassFn)(AActor *met, const void *data);

// [Doruk-Aksoy] The aim from a muzzle to what an Active shooter's eye sees along this aim, past the actors the shot passes; wallMask is the lines that stop it.
Aim FromMuzzle(AActor *source, const Aim &aim, fixed_t x, fixed_t y, fixed_t z, fixed_t range, uint32_t wallMask, PassFn passes, const void *data);

// [Doruk-Aksoy] FromMuzzle for a missile with these defaults spawned with its bottom at z, others standing where unlagged puts them for a missile's aim.
Aim MissileFromMuzzle(AActor *source, const Aim &aim, fixed_t x, fixed_t y, fixed_t z, AActor *missile);

}} // namespace zx::accurateaim

#endif
