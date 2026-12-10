// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Client-side thinkers and the thinker iterator, after UZDoom's vmiterators.cpp and its client-side spawns: a client-side object lives where it was made and runs its script there, and a server makes none.

#include "actor.h"
#include "dthinker.h"
#include "g_level.h"
#include "info.h"
#include "statnums.h"
#include "features/decorate-uzdoom/clientside.h"
#include "features/net-session/netrole.h"

// [rc4l] One script thinker iterator, which walks one side of the world as UZDoom's walks one of its two thinker lists.
class DThinkerIterator : public DObject, public FThinkerIterator
{
	DECLARE_ABSTRACT_CLASS(DThinkerIterator, DObject)
public:
	DThinkerIterator(const PClass *type, int statnum, bool clientSide) : FThinkerIterator(type, statnum), ClientSide(clientSide) {}

	// [rc4l] The next thinker of the type on the iterator's side, only of that class itself when exact.
	DThinker *Next(bool exact)
	{
		DThinker *found;
		while ((found = FThinkerIterator::Next()) != nullptr)
		{
			if (!zx::decorateuzdoom::ComputeOnCallersSide(zx::decorateuzdoom::IsClientSide(found), ClientSide)) continue;
			if (!exact || found->GetClass() == m_ParentType) return found;
		}
		return nullptr;
	}

private:
	bool ClientSide;
};

IMPLEMENT_ABSTRACT_CLASS(DThinkerIterator)

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/zscript.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/core/types.h"
#include "features/zscript/computation/fixedfield_compute.h"

namespace zs {

namespace {

// [rc4l] A double of map units as the engine's fixed_t, rounded as Actor.Spawn's position is.
fixed_t FixedOf(double value)
{
	return fixed_t::FromRaw(ComputeFixedFromDouble(value));
}

// [rc4l] An object that is client-side and never saved, as everything a client-side spawn makes is.
template<class T> T *MarkClientSide(T *obj)
{
	obj->ObjectFlags |= OF_ClientSide | OF_Transient;
	return obj;
}

} // namespace

DEFINE_ACTION_FUNCTION(DThinkerIterator, Create)
{
	PARAM_PROLOGUE;
	PARAM_CLASS(type, DThinker);
	PARAM_INT(statnum);
	PARAM_BOOL(clientSide);
	ACTION_RETURN_OBJECT(new DThinkerIterator(type, statnum, clientSide));
}

DEFINE_ACTION_FUNCTION(DThinkerIterator, Next)
{
	PARAM_SELF_PROLOGUE(DThinkerIterator);
	PARAM_BOOL(exact);
	ACTION_RETURN_OBJECT(self->Next(exact));
}

DEFINE_ACTION_FUNCTION(DThinkerIterator, Reinit)
{
	PARAM_SELF_PROLOGUE(DThinkerIterator);
	self->Reinit();
	return 0;
}

DEFINE_ACTION_FUNCTION(DObject, IsClientSide)
{
	PARAM_SELF_PROLOGUE(DObject);
	ACTION_RETURN_BOOL(zx::decorateuzdoom::IsClientSide(self));
}

// [rc4l] A thinker on this machine alone; a server makes none, as it holds no client-side actor either.
DEFINE_ACTION_FUNCTION(FLevelLocals, CreateClientSideThinker)
{
	PARAM_SELF_STRUCT_PROLOGUE(FLevelLocals);
	PARAM_CLASS_NOT_NULL(type, DThinker);
	PARAM_INT(statnum);
	const PClass *visual = PClass::FindClass("VisualThinker");
	if (type->IsDescendantOf(RUNTIME_CLASS(AActor))) ThrowAbortException(X_OTHER, "Actors cannot be created from this function");
	if (visual != nullptr && type->IsDescendantOf(visual)) ThrowAbortException(X_OTHER, "VisualThinkers cannot be created from this function");
	if (zx::net::IsServer() || type->bAbstract) ACTION_RETURN_OBJECT(nullptr);
	DThinker *thinker = MarkClientSide(static_cast<DThinker *>(type->CreateNew()));
	if (statnum >= 0 && statnum <= MAX_STATNUM) thinker->ChangeStatNum(statnum);
	ACTION_RETURN_OBJECT(thinker);
}

// [rc4l] A client-side actor on this machine alone, of a class that must be client-side; a server makes none.
DEFINE_ACTION_FUNCTION(AActor, SpawnClientSide)
{
	PARAM_PROLOGUE;
	PARAM_CLASS_NOT_NULL(type, AActor);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(z);
	PARAM_INT(replace);
	if (!zx::decorateuzdoom::IsClientSideClass(type)) ThrowAbortException(X_OTHER, "Tried to spawn a non-clientside Actor from a clientside spawn function.");
	if (zx::net::IsServer()) ACTION_RETURN_OBJECT(nullptr);
	ACTION_RETURN_OBJECT(AActor::StaticSpawn(type, FixedOf(x), FixedOf(y), FixedOf(z), replace_t(replace)));
}

} // namespace zs
