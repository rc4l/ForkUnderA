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
const KnownVirtual KnownVirtuals[] = {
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
};

constexpr int KnownCount = int(sizeof(KnownVirtuals) / sizeof(KnownVirtuals[0]));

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
		cls->ScriptOverrides = uint32_t(ComputeOverrideMask((const void *const *)cls->Virtuals.Data(), cls->Virtuals.Size(), Slots, KnownCount) & ancestors);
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
