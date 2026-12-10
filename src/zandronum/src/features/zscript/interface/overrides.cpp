// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/overrides.h"

#include "features/zscript/compat/printf.h"
#include "features/zscript/computation/overridemask_compute.h"
#include "features/zscript/core/types.h"
#include "features/zscript/interface/scriptcall.h"
#include "features/zscript/vm/vm.h"

namespace zs {

namespace {

struct KnownVirtual
{
	const char *Class;
	const char *Function;
	EScriptOverride Bit;
};

// [rc4l] In bit order, so a bit's place among the slots is its place here.
constexpr KnownVirtual KnownVirtuals[] = {
	{ "Thinker", "Tick", SO_Tick },
	{ "Thinker", "PostBeginPlay", SO_PostBeginPlay },
	{ "Actor", "BeginPlay", SO_BeginPlay },
	{ "Actor", "DamageMobj", SO_DamageMobj },
	{ "Actor", "CanCollideWith", SO_CanCollideWith },
	{ "BaseStatusBar", "Init", SO_SBarInit },
	{ "BaseStatusBar", "Draw", SO_SBarDraw },
	{ "BaseStatusBar", "Tick", SO_SBarTick },
	{ "BaseStatusBar", "AttachToPlayer", SO_SBarAttachToPlayer },
	{ "BaseStatusBar", "NewGame", SO_SBarNewGame },
	{ "BaseStatusBar", "ScreenSizeChanged", SO_SBarScreenSizeChanged },
	{ "BaseStatusBar", "FlashItem", SO_SBarFlashItem },
	{ "BaseStatusBar", "FlashCrosshair", SO_SBarFlashCrosshair },
	{ "BaseStatusBar", "ShowPop", SO_SBarShowPop },
	{ "BaseStatusBar", "MustDrawLog", SO_SBarMustDrawLog },
	{ "BaseStatusBar", "ReceivedWeapon", SO_SBarReceivedWeapon },
	{ "BaseStatusBar", "SetMugShotState", SO_SBarSetMugShotState },
	{ "HUDMessageBase", "Tick", SO_MsgTick },
	{ "HUDMessageBase", "Draw", SO_MsgDraw },
	{ "HUDMessageBase", "ScreenSizeChanged", SO_MsgScreenSizeChanged },
	{ "PlayerPawn", "PlayerThink", SO_PlayerThink },
	{ "PlayerPawn", "MovePlayer", SO_MovePlayer },
	{ "PlayerPawn", "CheckJump", SO_CheckJump },
	{ "Menu", "MenuEvent", SO_MenuEvent },
	{ "Menu", "OnUIEvent", SO_MenuUiEvent },
	{ "Menu", "MouseEvent", SO_MenuMouseEvent },
	{ "Menu", "Drawer", SO_MenuDrawer },
	{ "Menu", "Ticker", SO_MenuTicker },
	{ "Menu", "TranslateKeyboardEvents", SO_MenuTranslateKeys },
	{ "Menu", "OnReturn", SO_MenuOnReturn },
	{ "Inventory", "Use", SO_InvUse },
	{ "Inventory", "TryPickup", SO_InvTryPickup },
	{ "Inventory", "TryPickupRestricted", SO_InvTryPickupRestricted },
	{ "Inventory", "HandlePickup", SO_InvHandlePickup },
	{ "Inventory", "CreateCopy", SO_InvCreateCopy },
	{ "Inventory", "CreateTossable", SO_InvCreateTossable },
	{ "Inventory", "AttachToOwner", SO_InvAttachToOwner },
	{ "Inventory", "DetachFromOwner", SO_InvDetachFromOwner },
	{ "Inventory", "DoEffect", SO_InvDoEffect },
	{ "Inventory", "ModifyDamage", SO_InvModifyDamage },
	{ "Inventory", "AbsorbDamage", SO_InvAbsorbDamage },
	{ "Inventory", "GetSpeedFactor", SO_InvGetSpeedFactor },
	{ "Inventory", "GetBlend", SO_InvGetBlend },
	{ "Inventory", "OwnerDied", SO_InvOwnerDied },
	{ "Inventory", "PickupMessage", SO_InvPickupMessage },
	{ "Inventory", "PlayPickupSound", SO_InvPlayPickupSound },
	{ "Inventory", "DoPickupSpecial", SO_InvDoPickupSpecial },
	{ "Inventory", "SpecialDropAction", SO_InvSpecialDropAction },
	{ "Inventory", "ShouldStay", SO_InvShouldStay },
	{ "Inventory", "ShouldRespawn", SO_InvShouldRespawn },
	{ "Inventory", "Hide", SO_InvHide },
	{ "Inventory", "DepleteOrDestroy", SO_InvDepleteOrDestroy },
	{ "Inventory", "DrawPowerup", SO_InvDrawPowerup },
	{ "Weapon", "GetReadyState", SO_WeapGetReadyState },
	{ "Weapon", "GetUpState", SO_WeapGetUpState },
	{ "Weapon", "GetDownState", SO_WeapGetDownState },
	{ "Weapon", "GetAtkState", SO_WeapGetAtkState },
	{ "Weapon", "GetAltAtkState", SO_WeapGetAltAtkState },
	{ "Weapon", "EndPowerup", SO_WeapEndPowerup },
	{ "Weapon", "CheckAmmo", SO_WeapCheckAmmo },
	{ "Weapon", "DepleteAmmo", SO_WeapDepleteAmmo },
	{ "Menu", "OnInputEvent", SO_MenuInputEvent },
};

constexpr int KnownCount = int(sizeof(KnownVirtuals) / sizeof(KnownVirtuals[0]));
static_assert(ComputeInBitOrder(KnownVirtuals), "KnownVirtuals lists the overrides in bit order");

OverrideSlot Slots[KnownCount];
PClass *SlotClasses[KnownCount];

} // namespace

VMFunction *FindBaseVirtual(const char *className, const char *function)
{
	PClass *cls = PClass::FindClass(className);
	auto sym = cls != nullptr ? dyn_cast<PFunction>(cls->FindSymbol(function, false)) : nullptr;
	if (sym == nullptr) return nullptr;
	VMFunction *base = sym->Variants[0].Implementation;
	return base->VirtualIndex != ~0u ? base : nullptr;
}

void FindScriptOverrides()
{
	for (int i = 0; i < KnownCount; i++)
	{
		VMFunction *base = FindBaseVirtual(KnownVirtuals[i].Class, KnownVirtuals[i].Function);
		Slots[i] = { base != nullptr ? base->VirtualIndex : ~0u, base, KnownVirtuals[i].Bit };
		SlotClasses[i] = PClass::FindClass(KnownVirtuals[i].Class);
	}
	for (PClass *cls : PClass::m_Types)
	{
		if (cls->VMType == nullptr) continue;
		// [rc4l] A slot's index means its virtual only in the classes that descend from the one declaring it.
		uint64_t ancestors = 0;
		for (int i = 0; i < KnownCount; i++) if (SlotClasses[i] != nullptr && cls->IsDescendantOf(SlotClasses[i])) ancestors |= Slots[i].Bit;
		cls->ScriptOverrides = ComputeOverrideMask((const void *const *)cls->Virtuals.Data(), cls->Virtuals.Size(), Slots, KnownCount) & ancestors;
		// [rc4l] A class overriding a shim virtual is made as its C++ class's shim, whose virtuals run the overrides.
		if ((cls->ScriptOverrides & SO_ShimVirtuals) && cls->ConstructShim != nullptr) cls->ConstructNative = cls->ConstructShim;
	}
}

void ClearScriptOverrides()
{
	for (auto &slot : Slots) slot = { ~0u, nullptr, slot.Bit };
	for (auto &cls : SlotClasses) cls = nullptr;
}

VMFunction *ScriptOverride(const PClass *cls, EScriptOverride which)
{
	return cls->Virtuals[Slots[ComputeOverrideSlot(which)].Index];
}

void CallOverride(DObject *self, EScriptOverride which, VMValue *params, int count, VMReturn *ret, int numret)
{
	CallScript(ScriptOverride(self->GetClass(), which), params, count, ret, numret, self->GetClass(), ScriptCallKind::Class, nullptr);
}

void CallOverrideWith(DObject *self, EScriptOverride which, std::initializer_list<OverrideArg> args, OverrideResult result)
{
	constexpr int MaxParams = 10;
	VMValue params[MaxParams];
	FString strings[MaxParams];
	int count = 0;
	params[count++] = VMValue(self);
	for (const OverrideArg &arg : args)
	{
		assert(count < MaxParams);
		switch (arg.kind)
		{
		case OverrideArg::Int: params[count] = VMValue(arg.i); break;
		case OverrideArg::Float: params[count] = VMValue(arg.f); break;
		case OverrideArg::Pointer: params[count] = VMValue(const_cast<void *>(arg.p)); break;
		case OverrideArg::String:
			strings[count] = arg.s;
			params[count] = VMValue(&strings[count]);
			break;
		}
		count++;
	}
	VMReturn ret;
	switch (result.kind)
	{
	case OverrideResult::None: break;
	case OverrideResult::Int: ret.IntAt(static_cast<int *>(result.at)); break;
	case OverrideResult::Float: ret.FloatAt(static_cast<double *>(result.at)); break;
	case OverrideResult::Pointer: ret.PointerAt(static_cast<void **>(result.at)); break;
	case OverrideResult::String: ret.StringAt(static_cast<FString *>(result.at)); break;
	}
	const bool returns = result.kind != OverrideResult::None;
	CallOverride(self, which, params, count, returns ? &ret : nullptr, returns ? 1 : 0);
}

void RunOverride(DObject *self, EScriptOverride which)
{
	VMValue param(self);
	CallOverride(self, which, &param, 1, nullptr, 0);
}

// [rc4l] One actor's answer to whether it collides with other, passive when other is the one moving; yes without an override.
static bool Collides(DObject *self, DObject *other, bool passive)
{
	if (!(self->GetClass()->ScriptOverrides & SO_CanCollideWith)) return true;
	int result = 1;
	VMReturn ret(&result);
	VMValue params[3] = { VMValue(self), VMValue(other), VMValue(int(passive)) };
	CallOverride(self, SO_CanCollideWith, params, 3, &ret, 1);
	return result != 0;
}

bool CallCanCollideWith(DObject *mover, DObject *thing)
{
	return Collides(mover, thing, false) && Collides(thing, mover, true);
}

} // namespace zs
