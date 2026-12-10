// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/interface/eventslots.h"

#include "features/zscript/computation/overridemask_compute.h"
#include "features/zscript/core/types.h"
#include "features/zscript/interface/loadreport.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/vm/vm.h"

namespace zs {

namespace {

OverrideSlot Slots[EV_Count];

} // namespace

void FindEventSlots()
{
	for (int ev = 0; ev < EV_Count; ev++)
	{
		VMFunction *base = FindBaseVirtual("StaticEventHandler", ComputeScriptEvent(EScriptEvent(ev)).Name);
		Slots[ev] = { base != nullptr ? base->VirtualIndex : ~0u, base, ComputeEventBit(EScriptEvent(ev)) };
	}
	PClass *root = PClass::FindClass("StaticEventHandler");
	if (root == nullptr) return;
	for (PClass *cls : PClass::m_Types)
	{
		if (cls->VMType == nullptr || cls == root || !cls->IsDescendantOf(root)) continue;
		for (const std::string &name : ComputeUnsentEvents(EventMask(cls)))
		{
			AddLoadWarning(cls->VMType->mDefFileNo, WarnKind::NeverRuns, FStringf("%s.%s", cls->TypeName.GetChars(), name.c_str()), "");
		}
	}
}

void ClearEventSlots()
{
	for (int ev = 0; ev < EV_Count; ev++) Slots[ev] = { ~0u, nullptr, ComputeEventBit(EScriptEvent(ev)) };
}

uint64_t EventMask(const PClass *cls)
{
	return ComputeOverrideMask((const void *const *)cls->Virtuals.Data(), cls->Virtuals.Size(), Slots, EV_Count);
}

VMFunction *EventFunction(const PClass *cls, EScriptEvent ev)
{
	return cls->Virtuals[Slots[ev].Index];
}

} // namespace zs
