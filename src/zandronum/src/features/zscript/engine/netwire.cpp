// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the script field wire needs of the engine, an actor's net id and a state by its owner class and index as a save names it, what the snapshot needs of the fields, and a client's predicted fields of its own pawn.
#include "features/zscript/engine/netwire.h"
#include "features/zscript/interface/netfields.h"
#include "features/zscript/zscript.h"
#include "features/zscript/computation/predfields_compute.h"
#include "features/net-snapshot/scriptevents.h"
#include "features/net-session/netrole.h"
#include "actor.h"
#include "d_player.h"
#include "doomdef.h"
#include "doomstat.h"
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

// [rc4l] The client's own pawn and the server's latest values of its predicted fields, which each snapshot's events change.
struct PredictedShadow
{
	DObject *Pawn = nullptr;
	unsigned NetId = 0;
	std::vector<uint8_t> Values;
};

PredictedShadow Shadow;
PredictedFieldRing Ring(CLIENT_PREDICTION_TICS);

const std::vector<FieldSpan> *PredictedSpans(const DObject *obj)
{
	const NetSchema *schema = obj != nullptr ? obj->GetClass()->ScriptNetSchema : nullptr;
	return schema != nullptr && !schema->Predicted.empty() ? &schema->Predicted : nullptr;
}

// [rc4l] The client's own pawn when its class has predicted fields, else null.
DObject *PredictedPawn()
{
	if (!zx::net::InClientMode() || consoleplayer < 0 || consoleplayer >= MAXPLAYERS) return nullptr;
	DObject *pawn = players[consoleplayer].mo;
	return PredictedSpans(pawn) != nullptr ? pawn : nullptr;
}

// [rc4l] The pawn's predicted spans, its shadow begun from its class defaults when it is another pawn than the last.
const std::vector<FieldSpan> &ShadowFor(DObject *pawn)
{
	const std::vector<FieldSpan> &spans = *PredictedSpans(pawn);
	const unsigned id = ActorNetId(pawn);
	if (Shadow.Pawn != pawn || Shadow.NetId != id)
	{
		Shadow.Pawn = pawn;
		Shadow.NetId = id;
		const uint8_t *defaults = pawn->GetClass()->Defaults;
		ComputeSpansOut(defaults != nullptr ? defaults : reinterpret_cast<const uint8_t *>(pawn), spans, Shadow.Values);
		Ring.Clear();
	}
	return spans;
}

// [rc4l] An event's fields, the client's own pawn's written over the server's values it kept and kept again, so a field the event leaves out is the server's and not a prediction.
bool ApplyFields(DObject *obj, uint64_t mask, const uint8_t *p, size_t len, size_t at, DObject *(*objectOf)(unsigned))
{
	if (obj == nullptr || obj != PredictedPawn()) return ApplyNetFields(obj, mask, p, len, at, objectOf);
	const std::vector<FieldSpan> &spans = ShadowFor(obj);
	ComputeSpansIn(reinterpret_cast<uint8_t *>(obj), spans, Shadow.Values);
	const bool ok = ApplyNetFields(obj, mask, p, len, at, objectOf);
	ComputeSpansOut(reinterpret_cast<const uint8_t *>(obj), spans, Shadow.Values);
	return ok;
}

} // namespace

void SavePredictedFields(unsigned tic)
{
	DObject *pawn = PredictedPawn();
	if (pawn == nullptr) return;
	ShadowFor(pawn);
	Ring.Save(tic, Shadow.Values);
}

void RestorePredictedFields(DObject *pawn, unsigned tic)
{
	if (pawn == nullptr || pawn != PredictedPawn()) return;
	const std::vector<FieldSpan> &spans = ShadowFor(pawn);
	const std::vector<uint8_t> *saved = Ring.At(tic);
	ComputeSpansIn(reinterpret_cast<uint8_t *>(pawn), spans, saved != nullptr ? *saved : Shadow.Values);
}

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
	source.Apply = ApplyFields;
	source.ObjectCount = NetObjectCount;
	source.Object = NetObject;
	zx::netsnapshot::SetScriptFieldSource(source);
}

} // namespace zs
