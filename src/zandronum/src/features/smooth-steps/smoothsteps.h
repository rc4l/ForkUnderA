// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#pragma once

#include "basictypes.h"

class AActor;

namespace zx { namespace smoothsteps {

// [Doruk-Aksoy] P_Move walked a monster from one place to another, which is drawn over the tics to its next step.
void Stepped(AActor *actor, fixed_t fromX, fixed_t fromY, fixed_t fromZ);

// [Doruk-Aksoy] An actor was put beside another (features/warp), whose step it is drawn along.
void Follow(AActor *actor, const AActor *reference);

// [Doruk-Aksoy] An actor was put somewhere else at once, so nothing is left of its step.
void Forget(AActor *actor);

// [Doruk-Aksoy] Moves where an actor is drawn as this tic ends, and as it began, to where its step has it by then.
void Place(const AActor &live, fixed_t &x, fixed_t &y, fixed_t &z, fixed_t &prevX, fixed_t &prevY, fixed_t &prevZ);

}} // namespace zx::smoothsteps
