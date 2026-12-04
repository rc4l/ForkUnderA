// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_PHYSICSPROPS_COMPUTE_H
#define ZX_PHYSICSPROPS_COMPUTE_H

#include <cstdint>

// [Doruk-Aksoy] UZDoom's movement and item class properties in 16.16 fixed point, as the playsim reads them.
namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Where a float bob stands at a tic: its phase plus the map's tic times FloatBobFactor, as uzdoom@994078fe.
int64_t ComputeBobPosition(int phase, int maptime, int64_t factor);

// [Doruk-Aksoy] A float bob's offset scaled by FloatBobStrength, as uzdoom@2c7a0c87.
int64_t ComputeBobStrength(int64_t offset, int64_t strength);

// [Doruk-Aksoy] Whether Player.WaterClimbSpeed lifts a player out of water at all: 0 turns the climb off, as uzdoom@73159dac.
bool ComputeWaterClimbs(int64_t speed);

// [Doruk-Aksoy] The skill's drop factor for ammo, times its class's DropAmmoFactorMultiplier, as uzdoom@987a07bc.
int64_t ComputeDropAmmoFactor(int64_t skillFactor, int64_t multiplier);

}} // namespace zx::decorateuzdoom

#endif // ZX_PHYSICSPROPS_COMPUTE_H
