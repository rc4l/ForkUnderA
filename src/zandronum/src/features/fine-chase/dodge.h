// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Monsters of A_fua_Chase that step out of the way of shots (fua_DodgeChance).
#ifndef ZX_FINECHASE_DODGE_H
#define ZX_FINECHASE_DODGE_H

#include "tables.h"

class AActor;

namespace zx { namespace finechase {

// [Doruk-Aksoy] A chase call: from now on the monster watches for shots if its class dodges.
void WatchForShots(AActor *actor);
// [Doruk-Aksoy] A missile was fired, and each monster in its way that watches decides once whether to dodge it.
void ShotFired(AActor *missile);
// [Doruk-Aksoy] Whether it is stepping aside now, and which way.
bool Dodging(const AActor *actor, angle_t &heading);
// [Doruk-Aksoy] No room there, so it tries the other side.
void DodgeOtherWay(AActor *actor);

void ForgetDodger(AActor *actor);
void ForgetDodgers();

}} // namespace zx::finechase

#endif // ZX_FINECHASE_DODGE_H
