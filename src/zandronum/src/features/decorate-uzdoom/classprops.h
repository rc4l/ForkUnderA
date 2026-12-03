// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_CLASSPROPS_H
#define ZX_CLASSPROPS_H

#include "actor.h"
#include "p_local.h"
#include "s_sound.h"
#include "features/acs-parity/acsparity.h"

// [Doruk-Aksoy] The per-class values of UZDoom's DECORATE properties, read from the class as the defaults they are.
namespace zx { namespace decorateuzdoom {

inline fixed_t MissileChanceMult(AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_MissileChanceMult, FRACUNIT); }
inline fixed_t SelfDamageFactor(AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_SelfDamageFactor, FRACUNIT); }
inline fixed_t StealthAlpha(AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_StealthAlpha, 0); }
// [Doruk-Aksoy] Its own APROP_FriendlySeeBlocks, set by a script, over its class's (features/acs-parity).
inline int FriendlySeeBlocks(AActor *a) { return zx::acsparity::FriendlySeeBlocks(a); }
inline int MinRespawnTics(AActor *a) { return a->GetClass()->Meta.GetMetaInt(AMETA_MinRespawnTics, 0); }
inline int RespawnDice(AActor *a) { return a->GetClass()->Meta.GetMetaInt(AMETA_RespawnDice, 4); }
inline int PushSound(const AActor *a) { return a->GetClass()->Meta.GetMetaInt(AMETA_PushSound, 0); }
inline fixed_t MaxSlopeSteepness(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_MaxSlopeSteepness, STEEPSLOPE); }
inline fixed_t LandingSpeed(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_LandingSpeed, -8 * FRACUNIT); }
inline fixed_t FloatBobStrength(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_FloatBobStrength, FRACUNIT); }
inline fixed_t FloatBobFactor(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_FloatBobFactor, FRACUNIT); }
inline fixed_t DropAmmoFactorMultiplier(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_DropAmmoFactorMultiplier, FRACUNIT); }
inline fixed_t WaterClimbSpeed(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_WaterClimbSpeed, FRACUNIT * 7 / 2); }
inline bool ReflectType(const AActor *a) { return a->GetClass()->Meta.GetMetaInt(AMETA_ReflectType, 0) != 0; }
inline FName MorphMonsterClass(const AActor *a) { return ENamedName(a->GetClass()->Meta.GetMetaInt(AMETA_MorphMonsterClass, NAME_None)); }
// [Doruk-Aksoy] A puzzle item's own FailSound, else the player's *puzzfail, as uzdoom@d862bf43.
inline int PuzzFailSound(const AActor *a) { const int own = a->GetClass()->Meta.GetMetaInt(AMETA_PuzzFailSound, 0); return own != 0 ? own : int(S_FindSound("*puzzfail")); }

}} // namespace zx::decorateuzdoom

#endif // ZX_CLASSPROPS_H
