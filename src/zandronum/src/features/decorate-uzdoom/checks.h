// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEUZDOOM_CHECKS_H
#define ZX_DECORATEUZDOOM_CHECKS_H

#include "actor.h"

// [Doruk-Aksoy] UZDoom's true/false checks (checks.zs, inventory_util.zs), each the test its A_ jump jumps on; defined beside those jumps in thingdef_codeptr.cpp.
namespace zx { namespace decorateuzdoom {

bool CheckInventory(AActor *owner, const PClass *type, int amount);
bool CheckArmorType(AActor *self, FName type, int amount);
bool CheckIfSeen(AActor *self);
bool CheckSightOrRange(AActor *self, double range, bool twodi);
bool CheckRange(AActor *self, double range, bool twodi);
bool CheckLOF(AActor *self, int flags, fixed_t range, fixed_t minrange, angle_t angle, angle_t pitch,
	fixed_t offsetheight, fixed_t offsetwidth, int ptr_target, fixed_t offsetforward);
bool CheckIfTargetInLOS(AActor *self, angle_t fov, int flags, fixed_t dist_max, fixed_t dist_close);
bool CheckIfInTargetLOS(AActor *self, angle_t fov, int flags, fixed_t dist_max, fixed_t dist_close);
bool CheckBlock(AActor *self, int flags, int ptr, double xofs, double yofs, double zofs, double angle);

}} // namespace zx::decorateuzdoom

// [Doruk-Aksoy] A class's speed for the skill, its FastSpeed under fast monsters; defined in p_mobj.cpp, which spawns missiles at it.
fixed_t GetDefaultSpeed(const PClass *type);

#endif // ZX_DECORATEUZDOOM_CHECKS_H
