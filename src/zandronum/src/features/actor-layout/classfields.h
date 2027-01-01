// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] An actor class's values that nothing writes per actor, kept once on its FActorInfo rather than copied into every actor (AActor::Cls).
#ifndef ZX_CLASSFIELDS_H
#define ZX_CLASSFIELDS_H

#include "m_fixed.h"
#include "name.h"
#include "s_sound.h"

struct FState;

struct ZxClassFields
{
	// [Doruk-Aksoy] Zero, as a fresh class's defaults were (PClass::InitializeActorInfo), the sounds and names set here since their NoInit types skip it.
	ZxClassFields ()
	{
		RipSound = UseSound = BounceSound = WallBounceSound = CrushPainSound = FSoundID(0);
		PainType = DeathType = NAME_None;
	}

	FState *SeeState = NULL;
	fixed_t RipperDamageFactor = 0;	// [MGOOOOOO] Compounded per repeat hit on the same victim (FRACUNIT for none).
	fixed_t pushfactor = 0;
	int projectileKickback = 0;
	// [rc4l] MBF21 damage groups, 0 for vanilla (features/mbf21/computation/damage_groups_compute).
	int InfightingGroup = 0;
	int ProjectileGroup = 0;
	int SplashGroup = 0;
	// [MGOOOOOO] Ripper budgets, each 0 for unlimited (features/ripper/computation/ripper_compute).
	int RipperMaxDamage = 0;
	int RipperCount = 0;
	int RipperMaxCount = 0;
	int FuaBankAngle = 0;	// [Doruk-Aksoy] features/fine-chase: how far, in degrees, a flyer is drawn leaning into its turns.
	FSoundIDNoInit RipSound;	// [rc4l] MBF21: the sound a ripper makes ripping through a target, 0 for "misc/ripslop".
	FSoundIDNoInit UseSound;
	FSoundIDNoInit BounceSound;
	FSoundIDNoInit WallBounceSound;
	FSoundIDNoInit CrushPainSound;
	FNameNoInit PainType;
	FNameNoInit DeathType;
};

namespace zx { namespace actorlayout {
// [Doruk-Aksoy] Saves before this one held these fields in every actor, which AActor::Serialize reads past.
constexpr int kClassFieldsSaveVer = 4575;
}}

#endif
