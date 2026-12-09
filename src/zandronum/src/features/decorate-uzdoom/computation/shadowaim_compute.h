// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_SHADOWAIM_COMPUTE_H
#define ZX_SHADOWAIM_COMPUTE_H

#include <cstdint>

// [Doruk-Aksoy] UZDoom's shadow aim (shadowinlines.h): which shadow spoils a shooter's aim, and by how much.
namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] What spoils an aim: nothing, the shadowed target itself, or a SHADOWBLOCK actor in the line of fire.
enum class ShadowSeen { None, Target, Blocker };

// [Doruk-Aksoy] Whether shadows spoil this shooter's aim: unless it sees invisible, or always with +SHADOWAIM (uzdoom@162dbf05).
bool ComputeAffectedByShadows(bool seeInvisible, bool shadowAim);

// [Doruk-Aksoy] Whether the check traces the line of fire for a SHADOWBLOCK actor: a shadowed target, or a +DOSHADOWBLOCK shooter (uzdoom@c729b831).
bool ComputeShadowTraces(bool affected, bool targetShadowed, bool doShadowBlock);

// [Doruk-Aksoy] What the trace leaves spoiling the aim: a blocker it hit, else the target only when shadowed (uzdoom@3bc54d37, uzdoom@2c9b8f4e).
ShadowSeen ComputeShadowSeen(bool traced, bool targetShadowed, bool blockerHit);

// [Doruk-Aksoy] A spread angle times the shooter's ShadowAimFactor and the shadow's ShadowPenaltyFactor, both 16.16, unchanged at 1.0 (uzdoom@150e893c).
int64_t ComputeShadowSpread(int64_t spread, int64_t aimFactor, int64_t penaltyFactor);

}} // namespace zx::decorateuzdoom

#endif // ZX_SHADOWAIM_COMPUTE_H
