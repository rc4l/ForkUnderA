// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the script field wire needs of the engine, an actor's net id and a state by its owner class and index as a save names it, and what the snapshot needs of the fields.
#include "features/zscript/engine/netwire.h"
#include "features/zscript/interface/netfields.h"
#include "features/zscript/zscript.h"
#include "features/net-snapshot/scriptevents.h"
#include "actor.h"
#include "info.h"

namespace zs {

namespace {

unsigned ActorNetId(DObject *obj)
{
	return obj->IsKindOf(RUNTIME_CLASS(AActor)) ? (unsigned)static_cast<AActor *>(obj)->NetID : 0;
}

bool StateName(FState *state, std::string &owner, unsigned &index)
{
	const PClass *cls = FState::StaticFindStateOwner(state);
	if (cls == nullptr) return false;
	owner = cls->TypeName.GetChars();
	index = (unsigned)(state - cls->ActorInfo->OwnedStates);
	return true;
}

FState *StateAt(const char *owner, unsigned index)
{
	const PClass *cls = PClass::FindClass(owner);
	return cls != nullptr && cls->ActorInfo != nullptr && index < (unsigned)cls->ActorInfo->NumOwnedStates ? cls->ActorInfo->OwnedStates + index : nullptr;
}

} // namespace

void InstallNetWireHooks()
{
	NetWireHooks hooks;
	hooks.NetIdOf = ActorNetId;
	hooks.StateName = StateName;
	hooks.StateAt = StateAt;
	SetNetWireHooks(hooks);
	zx::netsnapshot::ScriptFieldSource source;
	source.HasFields = HasNetFields;
	source.Values = NetFieldValues;
	source.Apply = ApplyNetFields;
	source.ObjectCount = NetObjectCount;
	source.Object = NetObject;
	zx::netsnapshot::SetScriptFieldSource(source);
}

} // namespace zs
