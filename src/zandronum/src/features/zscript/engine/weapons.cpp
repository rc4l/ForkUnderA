// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Weapon as script sees it: the fields FUA's AWeapon keeps, and its virtuals, whose script overrides the class's shim runs and whose natives, the overrides' Super, run FUA's C++; and the layer a weapon state runs on.

#include "a_pickups.h"
#include "actor.h"
#include "info.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/decorate-uzdoom/actioncontext.h"
#include "features/zscript/zscript.h"
#include "features/zscript/engine/actors.h"
#include "features/zscript/vm/vm.h"

namespace zs {

DEFINE_FIELD(AWeapon, AmmoType1)
DEFINE_FIELD(AWeapon, AmmoType2)
DEFINE_FIELD(AWeapon, AmmoGive1)
DEFINE_FIELD(AWeapon, AmmoGive2)
DEFINE_FIELD(AWeapon, MinAmmo1)
DEFINE_FIELD(AWeapon, MinAmmo2)
DEFINE_FIELD(AWeapon, AmmoUse1)
DEFINE_FIELD(AWeapon, AmmoUse2)
DEFINE_FIELD(AWeapon, Kickback)
DEFINE_FIELD_FIXED(AWeapon, YAdjust, YAdjust)
DEFINE_FIELD(AWeapon, UpSound)
DEFINE_FIELD(AWeapon, ReadySound)
DEFINE_FIELD(AWeapon, SisterWeaponType)
DEFINE_FIELD(AWeapon, SelectionOrder)
DEFINE_FIELD(AWeapon, MinSelAmmo1)
DEFINE_FIELD(AWeapon, MinSelAmmo2)
DEFINE_FIELD(AWeapon, ReloadCounter)
DEFINE_FIELD(AWeapon, BobStyle)
DEFINE_FIELD_FIXED(AWeapon, BobSpeed, BobSpeed)
DEFINE_FIELD_FIXED(AWeapon, BobRangeX, BobRangeX)
DEFINE_FIELD_FIXED(AWeapon, BobRangeY, BobRangeY)
DEFINE_FIELD(AWeapon, Ammo1)
DEFINE_FIELD(AWeapon, Ammo2)
DEFINE_FIELD(AWeapon, SisterWeapon)
DEFINE_FIELD(AWeapon, FOVScale)
DEFINE_FIELD(AWeapon, Crosshair)
DEFINE_FIELD(AWeapon, GivenAsMorphWeapon)
DEFINE_FIELD(AWeapon, bAltFire)

// [rc4l] Each virtual's native is its overrides' Super: it runs the C++ virtual of the object's class, its shim stepping aside.
DEFINE_ACTION_FUNCTION(AWeapon, GetReadyState)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PlayBaseScope base(self, SO_WeapGetReadyState);
	ACTION_RETURN_STATE(self->GetReadyState());
}

DEFINE_ACTION_FUNCTION(AWeapon, GetUpState)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PlayBaseScope base(self, SO_WeapGetUpState);
	ACTION_RETURN_STATE(self->GetUpState());
}

DEFINE_ACTION_FUNCTION(AWeapon, GetDownState)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PlayBaseScope base(self, SO_WeapGetDownState);
	ACTION_RETURN_STATE(self->GetDownState());
}

DEFINE_ACTION_FUNCTION(AWeapon, GetAtkState)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PARAM_BOOL(hold);
	PlayBaseScope base(self, SO_WeapGetAtkState);
	ACTION_RETURN_STATE(self->GetAtkState(hold));
}

DEFINE_ACTION_FUNCTION(AWeapon, GetAltAtkState)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PARAM_BOOL(hold);
	PlayBaseScope base(self, SO_WeapGetAltAtkState);
	ACTION_RETURN_STATE(self->GetAltAtkState(hold));
}

DEFINE_ACTION_FUNCTION(AWeapon, EndPowerup)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PlayBaseScope base(self, SO_WeapEndPowerup);
	self->EndPowerup();
	return 0;
}

DEFINE_ACTION_FUNCTION(AWeapon, CheckAmmo)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PARAM_INT(fireMode);
	PARAM_BOOL(autoSwitch);
	PARAM_BOOL(requireAmmo);
	PARAM_INT(ammocount);
	PlayBaseScope base(self, SO_WeapCheckAmmo);
	ACTION_RETURN_BOOL(self->CheckAmmo(fireMode, autoSwitch, requireAmmo, ammocount));
}

DEFINE_ACTION_FUNCTION(AWeapon, DepleteAmmo)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	PARAM_BOOL(altFire);
	PARAM_BOOL(checkEnough);
	PARAM_INT(ammouse);
	PARAM_BOOL(forceammouse);
	PlayBaseScope base(self, SO_WeapDepleteAmmo);
	ACTION_RETURN_BOOL(self->DepleteAmmo(altFire, checkEnough, ammouse, forceammouse));
}

// [rc4l] The layer whose state calls it, 0 outside a player's layer, as UZDoom's.
DEFINE_ACTION_FUNCTION(AActor, OverlayID)
{
	PARAM_ACTION_PROLOGUE(AActor);
	const bool psprite = stateinfo != nullptr && stateinfo->StateType == zx::decorateuzdoom::kStateCallPsprite && self->player != nullptr;
	ACTION_RETURN_INT(psprite ? stateinfo->PSPIndex : 0);
}

DEFINE_ACTION_FUNCTION(AWeapon, PostMorphWeapon)
{
	PARAM_SELF_PROLOGUE(AWeapon);
	self->PostMorphWeapon();
	return 0;
}

} // namespace zs
