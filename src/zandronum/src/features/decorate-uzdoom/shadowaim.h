// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_SHADOWAIM_H
#define ZX_SHADOWAIM_H

#include <cstdint>

#include "actor.h"
#include "tables.h"

// [Doruk-Aksoy] UZDoom's shadow aim (uzdoom shadowinlines.h): the check every MF_SHADOW aiming site makes.
namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The actor whose shadow spoils self's aim at other (which may be null) from (x, y, z), else null, with its ShadowPenaltyFactor.
AActor *PerformShadowChecks(AActor *self, AActor *other, fixed_t x, fixed_t y, fixed_t z, fixed_t &penaltyFactor);

// [Doruk-Aksoy] One random step of a shadowed aim in angle units: a missile's 22.5/256 degrees, a face's or rail's 45/256, a monster's vertical hitscan aim's 28.388/256.
const int64_t SHADOW_STEP_MISSILE = int64_t(1) << 20;
const int64_t SHADOW_STEP_FACE = int64_t(1) << 21;
const int64_t SHADOW_STEP_AIMVERT = 1322977;

// [Doruk-Aksoy] A random spread of random2 steps, scaled by self's ShadowAimFactor and the penalty.
angle_t ShadowSpread(const AActor *self, int random2, int64_t step, fixed_t penaltyFactor);

}} // namespace zx::decorateuzdoom

#endif // ZX_SHADOWAIM_H
