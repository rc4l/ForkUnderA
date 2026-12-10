// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Library natives FUA's C++ does not export, run through FUA's DECORATE action of the same name: a call's arguments set into DECORATE's parameter slots, the action run as a { } block's call runs, and the jump or result it gave handed back.

#include <algorithm>
#include <cctype>
#include <map>
#include <vector>

#include "features/zscript/compat/engine.h"
#include "features/zscript/core/types.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/engine/actors.h"
#include "features/zscript/interface/decoratecalls.h"
#include "features/zscript/interface/standins.h"

// [rc4l] DECORATE's action macro of the same name; this file defines no natives of either kind.
#undef DEFINE_ACTION_FUNCTION

#include "actor.h"
#include "info.h"
#include "s_sound.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "features/decorate-blocks/blocks.h"
#include "features/decorate-uzdoom/computation/actioncontext_compute.h"

namespace zs {

namespace {

// [rc4l] A DECORATE parameter slot a script call fills: its value, or DECORATE's default for it.
class FxScriptArg : public ::FxExpression
{
public:
	::ExpVal Value;
	::FxExpression *Default = nullptr;

	FxScriptArg() : ::FxExpression(::FScriptPosition())
	{
		isresolved = true;
	}
	::ExpVal EvalExpression(AActor *self) override
	{
		return Default != nullptr ? Default->EvalExpression(self) : Value;
	}
};

// [rc4l] The action a native runs and how its arguments fill the action's parameters.
struct DecorateCall
{
	::actionf_p Action;
	int Defaults;
	std::string Codes;
	DecorateCallPlan Plan;
	std::vector<ScriptArg> Kinds;
	ScriptResult Result;
	int Implicit;
};

std::map<VMFunction *, DecorateCall> Calls;

// [rc4l] One call depth's slots in StateParams, which owns them; an action may run script that calls another.
struct SlotBlock
{
	int First = 0;
	std::vector<FxScriptArg *> Args;
};

std::vector<SlotBlock> Blocks;
unsigned Depth = 0;

SlotBlock &BlockFor(unsigned need)
{
	if (Blocks.size() <= Depth) Blocks.resize(Depth + 1);
	SlotBlock &block = Blocks[Depth];
	if (block.Args.size() < need)
	{
		const unsigned size = std::max(need, 32u);
		block.First = StateParams.Reserve(int(size), RUNTIME_CLASS(AActor));
		block.Args.clear();
		for (unsigned i = 0; i < size; i++)
		{
			block.Args.push_back(new FxScriptArg);
			StateParams.Set(block.First + int(i), block.Args.back());
		}
	}
	return block;
}

struct DepthScope
{
	DepthScope() { Depth++; }
	~DepthScope() { Depth--; }
};

// [rc4l] V is a call's VMValue or a default's TypedVMValue, which hold a value alike.
template<class V> const char *TextOf(ScriptArg kind, const V &v)
{
	return kind == ScriptArg::String ? v.sp->GetChars() : FName(ENamedName(v.i)).GetChars();
}

// [rc4l] A DECORATE colour marks a set one with alpha, since 0 means none.
int DecorateColor(int color)
{
	return (color != 0 && ((unsigned)color >> 24) == 0) ? (color | 0x01000000) : color;
}

// [rc4l] A script argument as the DECORATE parameter of a code reads it, its state labels found in the class the action reads them in.
template<class V> ::ExpVal Convert(ScriptArg kind, char code, const V &v, PClass *labels)
{
	::ExpVal val;
	switch (code)
	{
	case 'x':
		val.Type = VAL_Int;
		val.Int = kind == ScriptArg::Float ? int(v.f) : v.i;
		break;
	case 'y':
		val.Type = VAL_Float;
		val.Float = kind == ScriptArg::Float ? v.f : double(v.i);
		break;
	case 's':
		val.Type = VAL_Sound;
		val.Int = kind == ScriptArg::Sound ? v.i : int(::FSoundID(TextOf(kind, v)));
		break;
	case 't':
		val.Type = kind == ScriptArg::String ? VAL_String : VAL_Name;
		val.Int = kind == ScriptArg::String ? 0 : v.i;
		if (kind == ScriptArg::String) val.String = *v.sp;
		break;
	case 'l':
		val.Type = VAL_State;
		val.pointer = kind == ScriptArg::State ? v.a : ResolveStateLabel(v.i, labels);
		break;
	case 'c':
		val.Type = VAL_Color;
		val.Int = DecorateColor(v.i);
		break;
	default:
		val.Type = VAL_Class;
		val.pointer = kind == ScriptArg::Class ? v.a : const_cast<PClass *>(PClass::FindClass(TextOf(kind, v)));
		break;
	}
	return val;
}

// [rc4l] Whether an argument holds the value the script declares as its default, which DECORATE's own default then stands for.
bool IsScriptDefault(VMFunction *func, ScriptArg kind, unsigned reg, const VMValue &v)
{
	if (reg >= func->DefaultArgs.Size() || func->DefaultArgs[reg].Type == REGT_NIL) return false;
	const TypedVMValue &d = func->DefaultArgs[reg];
	switch (kind)
	{
	case ScriptArg::Float:
		return d.f == v.f;
	case ScriptArg::String:
		return *d.sp == *v.sp;
	case ScriptArg::State:
	case ScriptArg::Class:
		return d.a == v.a;
	default:
		return d.i == v.i;
	}
}

int CallDecorateAction(VMFunction *func, VMValue *params, int numparams, VMReturn *ret, int numret)
{
	const DecorateCall &call = Calls.at(func);
	AActor *self = static_cast<AActor *>(params[0].a);
	AActor *stateowner = self;
	FState *calling = self->state;
	StateCallData chain;
	chain.State = nullptr;
	chain.Result = true;
	StateCallData *statecall = nullptr;
	if (call.Implicit == 3)
	{
		if (params[1].a != nullptr) stateowner = static_cast<AActor *>(params[1].a);
		const FStateParamInfo *info = static_cast<const FStateParamInfo *>(params[2].a);
		if (info != nullptr)
		{
			calling = info->CallingState;
			if (info->StateType == zx::decorateuzdoom::kStateCallChain) statecall = &chain;
		}
	}
	PClass *labels = (call.Implicit == 3 ? stateowner : self)->GetClass();

	const unsigned passed = unsigned(numparams - call.Implicit);
	const unsigned fixed = unsigned(call.Plan.Codes.size());
	DepthScope depth;
	SlotBlock &block = BlockFor(1 + std::max(fixed, passed));
	unsigned slot = 0;
	if (call.Plan.VarArgs)
	{
		block.Args[slot]->Default = nullptr;
		block.Args[slot]->Value.Type = VAL_Int;
		block.Args[slot++]->Value.Int = int(passed);
	}
	for (unsigned i = 0; i < fixed; i++, slot++)
	{
		FxScriptArg *arg = block.Args[slot];
		const int source = call.Plan.Source[i];
		const bool optional = std::islower(static_cast<unsigned char>(call.Codes[i])) != 0;
		const unsigned reg = unsigned(call.Implicit) + unsigned(source);
		const bool given = source >= 0 && reg < unsigned(numparams);
		const bool atDefault = given && optional && call.Defaults >= 0 && IsScriptDefault(func, call.Kinds[source], reg, params[reg]);
		switch (ComputeDecorateArgSource(source, given, optional, call.Defaults >= 0, atDefault))
		{
		case ArgSource::DecorateDefault:
			arg->Default = StateParams.Get(call.Defaults + int(i));
			break;
		case ArgSource::Script:
			arg->Default = nullptr;
			arg->Value = Convert(call.Kinds[source], call.Plan.Codes[i], params[reg], labels);
			break;
		case ArgSource::ScriptDefault:
			arg->Default = nullptr;
			arg->Value = Convert(call.Kinds[source], call.Plan.Codes[i], reg < func->DefaultArgs.Size() ? func->DefaultArgs[reg] : TypedVMValue(), labels);
			break;
		}
	}
	for (unsigned i = fixed; i < passed; i++, slot++)
	{
		block.Args[slot]->Default = nullptr;
		block.Args[slot]->Value = Convert(call.Kinds.back(), call.Plan.Codes.back(), params[call.Implicit + int(i)], labels);
	}

	const zx::decorateblocks::CallOutcome out = zx::decorateblocks::RunActionCall(call.Action, self, stateowner, calling, block.First, statecall, call.Result == ScriptResult::State);
	if (numret < 1 || call.Result == ScriptResult::None) return 0;
	// [rc4l] The actors the action handed back, as UZDoom's A_FireProjectile returns what it spawned.
	if (call.Result == ScriptResult::Objects)
	{
		for (int i = 0; i < numret; i++) ret[i].SetPointer(i < 2 ? out.Actors[i] : nullptr);
		return numret;
	}
	if (call.Result == ScriptResult::State) ret[0].SetPointer(out.Jump);
	else ret[0].SetInt(out.Result);
	return 1;
}

VMFunction *BindThroughDecorateAction(PContainerType *owner, FName name, PPrototype *proto, uint32_t varFlags)
{
	PClassType *type = PType::toClass(owner);
	if (type == nullptr || type->Descriptor == nullptr) return nullptr;
	::PSymbol *sym = type->Descriptor->Symbols.FindSymbol(name, true);
	if (sym == nullptr || sym->SymbolType != SYM_ActionFunction) return nullptr;
	::PSymbolActionFunction *action = static_cast<::PSymbolActionFunction *>(sym);
	const std::string codes = action->Arguments.GetChars();
	DecorateCallPlan plan = DecoratePlan(proto, varFlags, codes, name.GetChars());
	if (!plan.Ok) return nullptr;

	VMFunction *func = MakeNativeCall(owner, name, &CallDecorateAction);
	DecorateCall &call = Calls[func];
	call.Action = action->Function;
	call.Defaults = action->defaultparameterindex;
	call.Codes = codes;
	call.Plan = plan;
	call.Implicit = ImplicitArgCount(varFlags);
	call.Result = ScriptResultOf(proto);
	for (unsigned i = unsigned(call.Implicit); i < proto->ArgumentTypes.Size(); i++)
	{
		if (proto->ArgumentTypes[i] != nullptr) call.Kinds.push_back(ScriptArgOf(proto->ArgumentTypes[i]));
	}
	return func;
}

} // namespace

void ForgetDecorateCalls()
{
	Calls.clear();
	Blocks.clear();
	Depth = 0;
}

void InstallDecorateCalls()
{
	ForgetDecorateCalls();
	BindThroughDecorate = &BindThroughDecorateAction;
}

} // namespace zs
