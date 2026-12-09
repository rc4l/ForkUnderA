// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/overrides.h"

#include "features/zscript/compat/printf.h"
#include "features/zscript/computation/overridemask_compute.h"
#include "features/zscript/core/types.h"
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
};

constexpr int KnownCount = int(sizeof(KnownVirtuals) / sizeof(KnownVirtuals[0]));

OverrideSlot Slots[KnownCount];

// [rc4l] The engine class's own function for the virtual, null when the library does not declare it.
VMFunction *BaseOf(const KnownVirtual &known)
{
	PClass *cls = PClass::FindClass(known.Class);
	auto sym = cls != nullptr ? dyn_cast<PFunction>(cls->FindSymbol(known.Function, false)) : nullptr;
	if (sym == nullptr) return nullptr;
	VMFunction *base = sym->Variants[0].Implementation;
	return base->VirtualIndex != ~0u ? base : nullptr;
}

} // namespace

void FindScriptOverrides()
{
	for (int i = 0; i < KnownCount; i++)
	{
		VMFunction *base = BaseOf(KnownVirtuals[i]);
		Slots[i] = { base != nullptr ? base->VirtualIndex : ~0u, base, KnownVirtuals[i].Bit };
	}
	for (PClass *cls : PClass::m_Types)
	{
		if (cls->VMType == nullptr) continue;
		cls->ScriptOverrides = ComputeOverrideMask((const void *const *)cls->Virtuals.Data(), cls->Virtuals.Size(), Slots, KnownCount);
	}
}

void ClearScriptOverrides()
{
	for (auto &slot : Slots) slot = { ~0u, nullptr, slot.Bit };
}

VMFunction *ScriptOverride(const PClass *cls, EScriptOverride which)
{
	return cls->Virtuals[Slots[ComputeOverrideSlot(which)].Index];
}

void CallOverride(DObject *self, EScriptOverride which, VMValue *params, int count, VMReturn *ret, int numret)
{
	try
	{
		VMCall(ScriptOverride(self->GetClass(), which), params, count, ret, numret);
	}
	catch (CVMAbortException &err)
	{
		err.MaybePrintMessage();
		Printf("%s", err.stacktrace.GetChars());
		I_Error("Script error in %s", self->GetClass()->TypeName.GetChars());
	}
}

void RunOverride(DObject *self, EScriptOverride which)
{
	VMValue param(self);
	CallOverride(self, which, &param, 1, nullptr, 0);
}

} // namespace zs
