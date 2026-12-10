// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script actor classes on FUA's DECORATE machinery: their actor info, properties, flags and states, and the trampoline a state runs its script function through.

#include <map>
#include <memory>

#include "features/zscript/compat/engine.h"
#include "features/zscript/core/types.h"
#include "features/zscript/frontend/zcc_parser.h"
#include "features/zscript/frontend/zcc_compile_doom.h"
#include "features/zscript/backend/codegen_doom.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/engine/actors.h"
#include "features/zscript/interface/scriptcall.h"
#include "features/zscript/interface/standins.h"

// [rc4l] DECORATE's action macro of the same name; this file defines no natives of either kind.
#undef DEFINE_ACTION_FUNCTION

#include "actor.h"
#include "info.h"
#include "doomerrors.h"
#include "m_alloc.h"
#include "m_random.h"
#include "network.h"
#include "p_lnspec.h"
#include "thingdef/thingdef.h"
#include "features/decorate-blocks/blocks.h"
#include "features/net-replication/actorstate.h"
#include "features/decorate-uzdoom/actioncontext.h"

extern FRandom pr_cajump;

namespace zs {

namespace {

// [rc4l] What DECORATE's parser keeps while it reads one actor, kept for each script actor class from its defaults to its states.
std::map<PClass *, std::unique_ptr<::Baggage>> Bags;
::Baggage *CurrentBag;

// [rc4l] The script functions states run, a state holding its place plus one in ParameterIndex.
TArray<VMFunction *> StateActions;

// [rc4l] A state's action: calls its script function with self, invoker and stateinfo, takes the state it returns as a jump, and a false it returns as its chain's failure.
void StateAction(AActor *self, AActor *stateowner, FState *state, int index, StateCallData *statecall)
{
	VMFunction *func = StateActions[index];
	// [rc4l] A weapon's state functions run on its owner's client too, which predicts its weapon as it does with DECORATE's.
	const bool psprite = zx::decorateuzdoom::g_actionContext.stateType == zx::decorateuzdoom::kStateCallPsprite;
	if (!(func->VarFlags & VARF_Native) && !IsNativeCall(func) && !(psprite ? PlayerScriptRunsHere(self) : OverrideRunsHere(self))) return;
	FStateParamInfo info = { state, zx::decorateuzdoom::g_actionContext.stateType, zx::decorateuzdoom::g_actionContext.pspIndex };
	VMValue params[3] = { VMValue(static_cast<DObject *>(self)), VMValue(static_cast<DObject *>(stateowner)), VMValue(static_cast<void *>(&info)) };
	FState *next = nullptr;
	int succeeded = 1;
	const PType *returns = func->Proto != nullptr && func->Proto->ReturnTypes.Size() > 0 ? func->Proto->ReturnTypes[0] : nullptr;
	VMReturn ret;
	if (returns == TypeState) ret.PointerAt((void **)&next);
	else if (returns == TypeBool) ret.IntAt(&succeeded);
	const bool wants = returns == TypeState || returns == TypeBool;
	CallScript(func, params, func->ImplicitArgs, wants ? &ret : nullptr, wants ? 1 : 0, self->GetClass(), ScriptCallKind::Class, nullptr);
	// [rc4l] A CustomInventory state that returns false fails its chain, as UZDoom's CallStateChain counts it.
	if (statecall != nullptr && !succeeded) statecall->Result = false;
	if (next != nullptr) zx::decorateblocks::ApplyJump(self, state, next, statecall, CLIENTUPDATE_FRAME);
}

void AddNativeFields(PClass *cls)
{
	FFlagDef *defs;
	int count;
	for (unsigned int list = 0; const PClass *owner = GetFlagList(list, defs, count); list++)
	{
		if (owner != cls) continue;
		for (int i = 0; i < count; i++)
		{
			if (defs[i].structoffset < 0) continue;
			PType *type = defs[i].fieldsize == 1 ? static_cast<PType *>(TypeUInt8) : defs[i].fieldsize == 2 ? static_cast<PType *>(TypeUInt16) : TypeUInt32;
			cls->VMType->AddNativeField(FStringf("b%s", defs[i].name).GetChars(), type, defs[i].structoffset, 0, defs[i].flagbit);
		}
	}
}

void InitActorClass(PClass *cls)
{
	PClass *parent = cls->ParentClass;
	cls->Defaults = (BYTE *)M_Malloc(cls->Size);
	memcpy(cls->Defaults, parent->Defaults, parent->Size);
	memset(cls->Defaults + parent->Size, 0, cls->Size - parent->Size);
	cls->Meta = parent->Meta;
	cls->Symbols.SetParentTable(&parent->Symbols);
	PClass::ActorHooks.Derived(parent, cls);
	InheritActorInfo(cls->ActorInfo, parent->ActorInfo);
	cls->InheritScriptMeta();
	auto &bag = Bags[cls];
	bag.reset(new ::Baggage);
	ResetBaggage(bag.get(), parent);
	bag->Info = cls->ActorInfo;
	bag->Lumpnum = -1;
}

int FindNativeProperty(PClass *cls, const char *name, const char **spec, FString &error)
{
	::FPropertyInfo *prop = FindProperty(name);
	if (prop == nullptr) return 0;
	if (!cls->IsDescendantOf(prop->cls))
	{
		error.Format("\"%s\" requires an actor of type \"%s\"", name, prop->cls->TypeName.GetChars());
		return -1;
	}
	*spec = prop->params;
	return 1;
}

bool SetNativeProperty(PClass *cls, const char *name, const TArray<FPropValue> &values, FString &error)
{
	TArray<FPropParam> params;
	FPropParam param;
	param.i = int(values.Size());
	params.Push(param);
	for (const FPropValue &value : values)
	{
		if (value.Kind == FPropValue::Int) param.i = value.IntVal;
		else if (value.Kind == FPropValue::Float) param.f = float(value.FloatVal);
		else param.s = value.StringVal.GetChars();
		params.Push(param);
	}
	try
	{
		FindProperty(name)->Handler((AActor *)cls->Defaults, cls->ActorInfo, *Bags[cls], &params[0]);
	}
	catch (CRecoverableError &err)
	{
		error = err.GetMessage();
		return false;
	}
	return true;
}

bool SetFlag(PClass *cls, const char *part1, const char *part2, bool set, FString &error)
{
	FFlagDef *fd = FindFlag(cls, part1, part2);
	if (fd == nullptr) return false;
	if (fd->structoffset == -1) HandleDeprecatedFlags((AActor *)cls->Defaults, cls->ActorInfo, set, fd->flagbit);
	else ModActorFlag((AActor *)cls->Defaults, fd, set);
	return true;
}

bool SetReplacement(PClass *cls, FName replaced)
{
	const PClass *replacee = PClass::FindClass(replaced);
	if (replacee == nullptr || replacee->ActorInfo == nullptr) return false;
	replacee->ActorInfo->Replacement = cls->ActorInfo;
	cls->ActorInfo->Replacee = replacee->ActorInfo;
	return true;
}

void BeginStates(PClass *cls)
{
	CurrentBag = Bags[cls].get();
}

void AddStateLabel(const char *label)
{
	CurrentBag->statedef.AddStateLabel(label);
}

int StateLabelIndex(FName label)
{
	return CurrentBag->statedef.GetStateLabelIndex(label);
}

int StateCount()
{
	return CurrentBag->statedef.GetStateCount();
}

bool AddStates(const FStateLineSpec &spec, const char *frames, FString &error)
{
	FState state;
	memset(&state, 0, sizeof(state));
	state.sprite = GetSpriteIndex(spec.Sprite);
	state.Tics = spec.Tics;
	state.TicRange = spec.TicRange;
	state.Fullbright = spec.Bright;
	state.Fast = spec.Fast;
	state.Slow = spec.Slow;
	state.CanRaise = spec.CanRaise;
	state.NoDelay = spec.NoDelay;
	state.Misc1 = spec.Misc1;
	state.Misc2 = spec.Misc2;
	if (spec.Action != nullptr)
	{
		state.ActionFunc = StateAction;
		state.ParameterIndex = int(StateActions.Push(spec.Action)) + 1;
	}
	if (CurrentBag->statedef.AddStates(&state, frames)) return true;
	error.Format("Invalid frame character string '%s'", frames);
	return false;
}

bool SetGoto(const char *label)
{
	return CurrentBag->statedef.SetGotoLabel(label);
}

bool SetStop()
{
	return CurrentBag->statedef.SetStop();
}

bool SetWait()
{
	return CurrentBag->statedef.SetWait();
}

bool SetLoop()
{
	return CurrentBag->statedef.SetLoop();
}

bool FinishStates(PClass *cls, FString &error)
{
	// [rc4l] FinishActor counts its errors on DECORATE's counter, which a script's must not reach.
	const int before = ::FScriptPosition::ErrorCounter;
	FinishActor(::FScriptPosition(cls->SourceLumpName.GetChars(), 0), cls->ActorInfo, *Bags[cls]);
	const int errors = ::FScriptPosition::ErrorCounter - before;
	::FScriptPosition::ErrorCounter = before;
	Bags.erase(cls);
	CurrentBag = nullptr;
	if (errors == 0) return true;
	error.Format("%s's states did not finish", cls->TypeName.GetChars());
	return false;
}

int FindLineSpecial(const char *name, int *min, int *max)
{
	return P_FindLineSpecial(name, min, max);
}

void StateNames(const char *label, TArray<FName> &names)
{
	names = MakeStateNameList(label);
}

FState *FindState(PClass *cls, int count, FName *names, bool exact)
{
	return cls->ActorInfo != nullptr ? cls->ActorInfo->FindState(count, names, exact) : nullptr;
}

FState *OwnStates(PClass *cls, int *count)
{
	*count = cls->ActorInfo != nullptr ? cls->ActorInfo->NumOwnedStates : 0;
	return cls->ActorInfo != nullptr ? cls->ActorInfo->OwnedStates : nullptr;
}

FState *StateAt(FState *states, int index)
{
	return states + index;
}

} // namespace

// [rc4l] A server tells its clients of an actor a script destroys, as DECORATE's removes do.
static void TellClientsOfDestroy(DObject *obj)
{
	if (obj->IsKindOf(RUNTIME_CLASS(AActor))) zx::netreplication::SendScriptDestroy(static_cast<AActor *>(obj));
}

void InstallActorHooks()
{
	BeforeScriptDestroy = TellClientsOfDestroy;
	ActorCompileHooks = { AddNativeFields, InitActorClass, FindNativeProperty, SetNativeProperty, SetFlag, SetReplacement,
		BeginStates, AddStateLabel, StateLabelIndex, StateCount, AddStates, SetGoto, SetStop, SetWait, SetLoop, FinishStates };
	ActorCodegenHooks = { FindLineSpecial, StateNames, FindState, OwnStates, StateAt, &pr_cajump, false };
}

FState *ResolveStateLabel(int label, PClass *cls)
{
	return StateLabels.GetState(label, cls);
}

void ForgetActorClasses()
{
	Bags.clear();
	CurrentBag = nullptr;
	StateActions.Clear();
}

} // namespace zs
