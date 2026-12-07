// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_CLASSPROPS_H
#define ZX_CLASSPROPS_H

#include <cstdint>

#include "actor.h"
#include "d_player.h"
#include "p_local.h"
#include "s_sound.h"
#include "features/acs-parity/acsparity.h"
#include "features/decorate-uzdoom/computation/physicsprops_compute.h"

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
inline fixed_t ShadowAimFactor(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_ShadowAimFactor, FRACUNIT); }
inline fixed_t ShadowPenaltyFactor(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_ShadowPenaltyFactor, FRACUNIT); }
inline fixed_t FloatBobStrength(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_FloatBobStrength, FRACUNIT); }
inline fixed_t FloatBobFactor(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_FloatBobFactor, FRACUNIT); }
inline fixed_t DropAmmoFactorMultiplier(const AActor *a) { return a->GetClass()->Meta.GetMetaFixed(AMETA_DropAmmoFactorMultiplier, FRACUNIT); }
inline bool ReflectType(const AActor *a) { return a->GetClass()->Meta.GetMetaInt(AMETA_ReflectType, 0) != 0; }
inline FName MorphMonsterClass(const AActor *a) { return ENamedName(a->GetClass()->Meta.GetMetaInt(AMETA_MorphMonsterClass, NAME_None)); }
// [Doruk-Aksoy] The FOV a non-player camera of this class shows, as uzdoom@42db31b816.
inline float CameraFOV(const PClass *cls) { return float(FIXED2DBL(cls->Meta.GetMetaFixed(AMETA_CameraFOV, 90 * FRACUNIT))); }
// [Doruk-Aksoy] A player pawn's own view bob multiplier, its bob's speed in tics, its flying bob multiplier and its water climb speed, which scripts may change.
inline const APlayerPawn *PawnOf(const AActor *a) { return a->IsKindOf(RUNTIME_CLASS(APlayerPawn)) ? static_cast<const APlayerPawn *>(a) : nullptr; }
inline fixed_t ViewBob(const AActor *a) { return PawnOf(a) != nullptr ? PawnOf(a)->ViewBob : fixed_t(FRACUNIT); }
inline fixed_t ViewBobSpeed(const AActor *a) { return PawnOf(a) != nullptr ? PawnOf(a)->ViewBobSpeed : fixed_t(20 * FRACUNIT); }
inline fixed_t FlyBob(const AActor *a) { return PawnOf(a) != nullptr ? PawnOf(a)->FlyBob : fixed_t(FRACUNIT); }
inline fixed_t WaterClimbSpeed(const AActor *a) { return PawnOf(a) != nullptr ? PawnOf(a)->WaterClimbSpeed : fixed_t(FRACUNIT * 7 / 2); }
// [Doruk-Aksoy] A weapon class's scale for its layers, Doom's 1.0 by 1.2 by default (uzdoom@0b93aef776).
inline float WeaponScaleX(const PClass *cls) { return float(FIXED2DBL(cls->Meta.GetMetaFixed(AMETA_WeaponScaleX, FRACUNIT))); }
inline float WeaponScaleY(const PClass *cls) { return zx::decorateuzdoom::ComputeWeaponScaleY(int64_t(cls->Meta.GetMetaFixed(AMETA_WeaponScaleY, FRACUNIT * 6 / 5))); }
// [Doruk-Aksoy] A weapon class's LookScale, 0 (no adjustment) by default (uzdoom@cabe0c583e).
inline float LookScale(const PClass *cls) { return float(FIXED2DBL(cls->Meta.GetMetaFixed(AMETA_LookScale, 0))); }
// [Doruk-Aksoy] A puzzle item's own FailSound, else the player's *puzzfail, as uzdoom@d862bf43.
inline int PuzzFailSound(const AActor *a) { const int own = a->GetClass()->Meta.GetMetaInt(AMETA_PuzzFailSound, 0); return own != 0 ? own : int(S_FindSound("*puzzfail")); }

}} // namespace zx::decorateuzdoom

#endif // ZX_CLASSPROPS_H
