// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/scripting/backend/codegen_doom.cpp, inside namespace zs; its natives that touch the engine live in features/zscript/engine/actornatives.cpp.
/*
** codegen_doom.cpp
**
** Doom-specific code generation.
**
**---------------------------------------------------------------------------
**
** Copyright 2008-2017 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

#include <stdlib.h>
#include "features/zscript/compat/basics.h"

#include "features/zscript/backend/codegen_doom.h"
#include "features/zscript/backend/gamecodegen.h"
#include "features/zscript/compat/engine.h"
#include "features/zscript/compat/printf.h"

namespace zs {

FActorCodegenHooks ActorCodegenHooks = {};
FStateLabelStorage StateLabels;

PFunction* FindBuiltinFunction(FName funcname);

//==========================================================================
//
// [rc4l] FUA has no PClassActor: an actor class is one that descends from Actor.
//
//==========================================================================

bool isActor(PContainerType *type)
{
	auto cls = PType::toClass(type);
	return cls ? cls->Descriptor->IsDescendantOf(NAME_Actor) : false;
}

PClass *ValidateActor(PClass *cls)
{
	return cls != nullptr && cls->IsDescendantOf(NAME_Actor) ? cls : nullptr;
}

static PClass *FindActorClass(FName name)
{
	return ValidateActor(PClass::FindClass(name));
}

//==========================================================================
//
// [rc4l] The label's names, the engine's death aliases resolved, or just the dotted parts without an engine.
//
//==========================================================================

static TArray<FName> StateNameList(const char *label)
{
	TArray<FName> names;
	if (ActorCodegenHooks.StateNames != nullptr)
	{
		ActorCodegenHooks.StateNames(label, names);
		return names;
	}
	FString rest = label;
	for (;;)
	{
		const long dot = rest.IndexOf('.');
		if (dot < 0)
		{
			names.Push(FName(rest.GetChars()));
			return names;
		}
		names.Push(FName(rest.Left(dot).GetChars()));
		rest = rest.Mid(dot + 1);
	}
}

//==========================================================================
//
// FStateLabelStorage
//
//==========================================================================

int FStateLabelStorage::AddPointer(FState *ptr)
{
	if (ptr != nullptr)
	{
		int pos = Storage.Reserve(sizeof(ptr) + sizeof(int));
		memset(&Storage[pos], 0, sizeof(int));
		memcpy(&Storage[pos + sizeof(int)], &ptr, sizeof(ptr));
		return pos / 4 + 1;
	}
	else return 0;
}

int FStateLabelStorage::AddNames(TArray<FName> &names)
{
	int siz = names.Size();
	if (siz > 1)
	{
		int pos = Storage.Reserve(sizeof(int) + sizeof(FName) * names.Size());
		memcpy(&Storage[pos], &siz, sizeof(int));
		memcpy(&Storage[pos + sizeof(int)], &names[0], sizeof(FName) * names.Size());
		return pos / 4 + 1;
	}
	else
	{
		// don't store single name states in the array.
		return names[0].GetIndex() + 0x10000000;
	}
}

FState *FStateLabelStorage::GetState(int pos, PClass *cls, bool exact)
{
	if (pos >= 0x10000000)
	{
		FName name = ENamedName(pos - 0x10000000);
		return cls != nullptr ? ActorCodegenHooks.FindState(cls, 1, &name, exact) : nullptr;
	}
	if (pos <= 0) return nullptr;
	const unsigned at = unsigned(pos - 1) * 4;
	int count;
	memcpy(&count, &Storage[at], sizeof(int));
	if (count == 0)
	{
		FState *state;
		memcpy(&state, &Storage[at + sizeof(int)], sizeof(state));
		return state;
	}
	return cls != nullptr ? ActorCodegenHooks.FindState(cls, count, reinterpret_cast<FName *>(&Storage[at + sizeof(int)]), exact) : nullptr;
}

//==========================================================================
//
//
//
//==========================================================================

static bool ShouldAllowDoomVirtual(FName name, unsigned index, PType* arg, PType* varg)
{
	return (name == NAME_Morph && index == 3u && arg->isClassPointer() && varg->isClassPointer()
			&& PType::toClassPointer(varg)->ClassRestriction->TypeName == NAME_Actor
			&& PType::toClassPointer(arg)->ClassRestriction->TypeName == NAME_MorphedMonster);
}

//==========================================================================
//
//
//
//==========================================================================

ExpEmit FxFStateOffset::Emit(VMFunctionBuilder* build)
{
	auto sym = FindBuiltinFunction(NAME_BuiltinStateOffset);
	assert(sym);
	VMFunction* callfunc = sym->Variants[0].Implementation;

	assert(State && Offset);

	FunctionCallEmitter emitters(callfunc);
	emitters.AddParameter(build, State);
	emitters.AddParameter(build, Offset);
	emitters.AddReturn(REGT_POINTER);
	return emitters.EmitCall(build);
}

FxExpression* FxFStateOffset::Resolve(FCompileContext& ctx)
{
	CHECKRESOLVED();
	if (State && Offset)
	{
		RESOLVE(State, ctx);
		RESOLVE(Offset, ctx);
		ABORT(State && Offset);

		assert(State->ValueType == ValueType);
		assert(Offset->IsInteger());
	}

	return this;
};

FxFStateOffset::FxFStateOffset(FxExpression* state, FxExpression* offset, const FScriptPosition& pos)
	: FxExpression(EFX_FStateOffset, pos)
{
	assert(state && offset);
	State = state;
	Offset = offset;
	ValueType = TypeState;
}

FxFStateOffset::~FxFStateOffset()
{
	SAFE_DELETE(State);
	SAFE_DELETE(Offset);
}

//==========================================================================
//
//
//
//==========================================================================

static FxExpression *CustomTypeCast(FxTypeCast *func, FCompileContext &ctx)
{
	if (func->ValueType == TypeStateLabel)
	{
		auto& basex = func->basex;
		auto& ScriptPosition = func->ScriptPosition;
		if (basex->ValueType == TypeNullPtr)
		{
			auto x = new FxConstant(0, ScriptPosition);
			x->ValueType = TypeStateLabel;
			delete func;
			return x;
		}
		// Right now this only supports string constants. There should be an option to pass a string variable, too.
		if (basex->isConstant() && (basex->ValueType == TypeString || basex->ValueType == TypeName))
		{
			FString s= static_cast<FxConstant *>(basex)->GetValue().GetString();
			if (s.Len() == 0 && !ctx.FromDecorate)	// DECORATE should never get here at all, but let's better be safe.
			{
				ScriptPosition.Message(MSG_ERROR, "State jump to empty label.");
				delete func;
				return nullptr;
			}
			FxExpression *x = new FxMultiNameState(s.GetChars(), basex->ScriptPosition);
			x = x->Resolve(ctx);
			// [rc4l] The label's string constant goes with the cast, as the state holds a copy.
			delete func;
			return x;
		}
		else if (basex->IsNumeric() && basex->ValueType != TypeSound && basex->ValueType != TypeColor)
		{
			if (ctx.StateIndex < 0)
			{
				ScriptPosition.Message(MSG_ERROR, "State jumps with index can only be used in anonymous state functions.");
				delete func;
				return nullptr;
			}
			if (ctx.StateCount != 1)
			{
				ScriptPosition.Message(MSG_ERROR, "State jumps with index cannot be used on multistate definitions");
				delete func;
				return nullptr;
			}
			if (basex->isConstant())
			{
				int i = static_cast<FxConstant *>(basex)->GetValue().GetInt();
				if (i <= 0)
				{
					ScriptPosition.Message(MSG_ERROR, "State index must be positive");
					delete func;
					return nullptr;
				}
				FxExpression *x = new FxStateByIndex(ctx.StateIndex + i, ScriptPosition);
				x = x->Resolve(ctx);
				basex = nullptr;
				delete func;
				return x;
			}
			else
			{
				FxExpression *x = new FxRuntimeStateIndex(basex);
				x = x->Resolve(ctx);
				basex = nullptr;
				delete func;
				return x;
			}
		}
	}
	return func;
}

//==========================================================================
//
//
//
//==========================================================================

static FxExpression* CheckForCustomAddition(FxAddSub *func, FCompileContext &ctx)
{
	if (func->left->ValueType == TypeState && func->right->IsInteger() && func->Operator == '+' && !func->left->isConstant())
	{
		// This has to be locked down unlike previously. As such it's now a significiantly slower builtin. :)
		auto expr = new FxFStateOffset(func->left, func->right, func->ScriptPosition);
		func->left = nullptr;
		func->right = nullptr;
		return expr;
	}
	return nullptr;
}

//==========================================================================
//
//
//
//==========================================================================

static FxExpression* CheckForDefault(FxIdentifier* func, FCompileContext& ctx)
{
	auto& ScriptPosition = func->ScriptPosition;

	if (func->Identifier == NAME_Default)
	{
		if (ctx.Function == nullptr)
		{
			ScriptPosition.Message(MSG_ERROR, "Unable to access class defaults from constant declaration");
			delete func;
			return nullptr;
		}
		if (ctx.Function->Variants[0].SelfClass == nullptr)
		{
			ScriptPosition.Message(MSG_ERROR, "Unable to access class defaults from static function");
			delete func;
			return nullptr;
		}
		if (!isActor(ctx.Function->Variants[0].SelfClass))
		{
			ScriptPosition.Message(MSG_ERROR, "'Default' requires an actor type.");
			delete func;
			return nullptr;
		}

		FxExpression* x = new FxClassDefaults(new FxSelf(ScriptPosition), ScriptPosition);
		delete func;
		return x->Resolve(ctx);
	}
	return func;
}

static FxExpression* CheckForLineSpecial(FxIdentifier* func, FCompileContext& ctx)
{
	auto& ScriptPosition = func->ScriptPosition;

	// and line specials
	int num;
	if (ActorCodegenHooks.FindLineSpecial != nullptr && (num = ActorCodegenHooks.FindLineSpecial(func->Identifier.GetChars(), nullptr, nullptr)))
	{
		ScriptPosition.Message(MSG_DEBUGLOG, "Resolving name '%s' as line special %d\n", func->Identifier.GetChars(), num);
		auto newex = new FxConstant(num, ScriptPosition);
		delete func;
		return newex? newex->Resolve(ctx) : nullptr;
	}
	return func;
}

//==========================================================================
//
//
//
//==========================================================================

static FxExpression *ResolveForDefault(FxIdentifier *expr, FxExpression*& object, PContainerType* objtype, FCompileContext &ctx)
{

	if (expr->Identifier == NAME_Default)
	{
		if (!isActor(objtype))
		{
			expr->ScriptPosition.Message(MSG_ERROR, "'Default' requires an actor type.");
			delete object;
			object = nullptr;
			return nullptr;
		}

		FxExpression * x = new FxClassDefaults(object, expr->ScriptPosition);
		object = nullptr;
		delete expr;
		return x->Resolve(ctx);
	}
	return expr;
}


//==========================================================================
//
//
//
//==========================================================================

static FxExpression* CheckForMemberDefault(FxStructMember *func, FCompileContext &ctx)
{
	auto& membervar = func->membervar;
	auto& classx = func->classx;
	auto& ScriptPosition = func->ScriptPosition;

	if (membervar->SymbolName == NAME_Default)
	{
		if (!classx->ValueType->isObjectPointer()
			|| !static_cast<PObjectPointer *>(classx->ValueType)->PointedClass()->IsDescendantOf(NAME_Actor))
		{
			ScriptPosition.Message(MSG_ERROR, "'Default' requires an actor type");
			delete func;
			return nullptr;
		}
		FxExpression * x = new FxClassDefaults(classx, ScriptPosition);
		classx = nullptr;
		delete func;
		return x->Resolve(ctx);
	}
	return func;
}

//==========================================================================
//
// FxVMFunctionCall :: UnravelVarArgAJump
//
// Converts A_Jump(chance, a, b, c, d) -> A_Jump(chance, RandomPick[cajump](a, b, c, d))
// so that varargs are restricted to either text formatting or graphics drawing.
//
//==========================================================================

static bool UnravelVarArgAJump(FxVMFunctionCall *func, FCompileContext &ctx)
{
	auto& ArgList = func->ArgList;
	FArgumentList rplist;

	for (unsigned i = 1; i < ArgList.Size(); i++)
	{
		// This needs a bit of casting voodoo because RandomPick wants integer parameters.
		auto x = new FxIntCast(new FxTypeCast(ArgList[i], TypeStateLabel, true, true), true, true);
		rplist.Push(x->Resolve(ctx));
		ArgList[i] = nullptr;
		if (rplist[i - 1] == nullptr)
		{
			return false;
		}
	}
	// [rc4l] FUA's DECORATE pr_cajump, from the engine, so script and DECORATE jumps draw from the one stream.
	FxExpression *x = new FxRandomPick(ActorCodegenHooks.CustomJump, rplist, false, func->ScriptPosition, true);
	x = x->Resolve(ctx);
	// This cannot be done with a cast because that interprets the value as an index.
	// All we want here is to take the literal value and change its type.
	if (x) x->ValueType = TypeStateLabel;
	ArgList[1] = x;
	ArgList.Clamp(2);
	return x != nullptr;
}

static bool AJumpProcessing(FxVMFunctionCall *func, FCompileContext &ctx)
{
	// Unfortunately the PrintableName is the only safe thing to catch this special case here.
	// [RL0] It's not valid to access Variant::Implementation on function pointer calls, so skip this
	if (!func->FnPtrCall && stricmp(func->Function->Variants[0].Implementation->QualifiedName, "Actor.A_Jump") == 0)
	{
		// Unravel the varargs part of this function here so that the VM->native interface does not have to deal with it anymore.
		if (func->ArgList.Size() > 2)
		{
			auto ret = UnravelVarArgAJump(func, ctx);
			if (!ret)
			{
				return false;
			}
		}
	}
	return true;
}

//==========================================================================
//
//
//
//==========================================================================

bool CheckArgSize(FName fname, FArgumentList &args, int min, int max, FScriptPosition &sc);

static FxExpression *ResolveGlobalCustomFunction(FxFunctionCall *func, FCompileContext &ctx)
{
	auto& ScriptPosition = func->ScriptPosition;
	if (func->MethodName == NAME_GetDefaultByType)
	{
		if (CheckArgSize(NAME_GetDefaultByType, func->ArgList, 1, 1, ScriptPosition))
		{
			auto newfunc = new FxGetDefaultByType(func->ArgList[0]);
			func->ArgList[0] = nullptr;
			delete func;
			return newfunc->Resolve(ctx);
		}
	}

	int min = 0, max = 0, special = 0;
	if (func->MethodName == NAME_ACS_NamedExecuteWithResult || func->MethodName == NAME_CallACS)
	{
		// [rc4l] The special's number from the engine's table, which the headless tests do not have.
		special = ActorCodegenHooks.FindLineSpecial != nullptr ? -ActorCodegenHooks.FindLineSpecial("ACS_ExecuteWithResult", nullptr, nullptr) : 0;
		min = 1;
		max = 5;
	}
	else if (ActorCodegenHooks.FindLineSpecial != nullptr)
	{
		// This alias is needed because Actor has a Teleport function.
		if (func->MethodName == NAME_TeleportSpecial) func->MethodName = NAME_Teleport;
		special = ActorCodegenHooks.FindLineSpecial(func->MethodName.GetChars(), &min, &max);
	}
	if (special != 0 && min >= 0)
	{
		int paramcount = func->ArgList.Size();
		if (ctx.Function == nullptr || ctx.Class == nullptr)
		{
			ScriptPosition.Message(MSG_ERROR, "Unable to call action special %s from constant declaration", func->MethodName.GetChars());
			delete func;
			return nullptr;
		}
		else if (paramcount < min)
		{
			ScriptPosition.Message(MSG_ERROR, "Not enough parameters for '%s' (expected %d, got %d)",
				func->MethodName.GetChars(), min, paramcount);
			delete func;
			return nullptr;
		}
		else if (paramcount > max)
		{
			ScriptPosition.Message(MSG_ERROR, "too many parameters for '%s' (expected %d, got %d)",
				func->MethodName.GetChars(), max, paramcount);
			delete func;
			return nullptr;
		}
		FxExpression *self = (ctx.Function && (ctx.Function->Variants[0].Flags & VARF_Method) && isActor(ctx.Class)) ? new FxSelf(ScriptPosition) : (FxExpression*)new FxConstant(ScriptPosition);
		FxExpression *x = new FxActionSpecialCall(self, special, func->ArgList, ScriptPosition);
		delete func;
		return x->Resolve(ctx);
	}
	return func;
}



//==========================================================================
//
// FxActionSpecialCall
//
// If special is negative, then the first argument will be treated as a
// name for ACS_NamedExecuteWithResult.
//
//==========================================================================

FxActionSpecialCall::FxActionSpecialCall(FxExpression *self, int special, FArgumentList &args, const FScriptPosition &pos)
: FxExpression(EFX_ActionSpecialCall, pos)
{
	Self = self;
	Special = special;
	ArgList = std::move(args);
	while (ArgList.Size() < 5)
	{
		ArgList.Push(new FxConstant(0, ScriptPosition));
	}
}

//==========================================================================
//
//
//
//==========================================================================

FxActionSpecialCall::~FxActionSpecialCall()
{
	SAFE_DELETE(Self);
}

//==========================================================================
//
//
//
//==========================================================================

FxExpression *FxActionSpecialCall::Resolve(FCompileContext& ctx)
{
	CHECKRESOLVED();
	bool failed = false;

	SAFE_RESOLVE_OPT(Self, ctx);
	for (unsigned i = 0; i < ArgList.Size(); i++)
	{
		ArgList[i] = ArgList[i]->Resolve(ctx);
		if (ArgList[i] == nullptr)
		{
			failed = true;
		}
		else if (Special < 0 && i == 0)
		{
			if (ArgList[i]->ValueType == TypeString)
			{
				ArgList[i] = new FxNameCast(ArgList[i]);
				ArgList[i] = ArgList[i]->Resolve(ctx);
				if (ArgList[i] == nullptr)
				{
					failed = true;
				}
			}
			else if (ArgList[i]->ValueType != TypeName)
			{
				ScriptPosition.Message(MSG_ERROR, "Name expected for parameter %d", i);
				failed = true;
			}
		}
		else if (!ArgList[i]->IsInteger())
		{
			if (ArgList[i]->ValueType->GetRegType() == REGT_FLOAT /* lax */)
			{
				ArgList[i] = new FxIntCast(ArgList[i], ctx.FromDecorate);
				ArgList[i] = ArgList[i]->Resolve(ctx);
				if (ArgList[i] == nullptr)
				{
					delete this;
					return nullptr;
				}
			}
			else
			{
				ScriptPosition.Message(MSG_ERROR, "Integer expected for parameter %d", i);
				failed = true;
			}
		}
	}


	if (failed)
	{
		delete this;
		return nullptr;
	}
	ValueType = TypeSInt32;
	return this;
}


//==========================================================================
//
//
//
//==========================================================================

ExpEmit FxActionSpecialCall::Emit(VMFunctionBuilder *build)
{
	unsigned i = 0;

	// Call the BuiltinCallLineSpecial function to perform the desired special.
	auto sym = FindBuiltinFunction(NAME_BuiltinCallLineSpecial);

	assert(sym);
	auto callfunc = sym->Variants[0].Implementation;

	FunctionCallEmitter emitters(callfunc);

	emitters.AddParameterIntConst(abs(Special));			// pass special number
	emitters.AddParameter(build, Self);


	for (; i < ArgList.Size(); ++i)
	{
		FxExpression *argex = ArgList[i];
		if (Special < 0 && i == 0)
		{
			assert(argex->ValueType == TypeName);
			assert(argex->isConstant());
			emitters.AddParameterIntConst(-static_cast<FxConstant *>(argex)->GetValue().GetName().GetIndex());
		}
		else
		{
			assert(argex->ValueType->GetRegType() == REGT_INT);
			if (argex->isConstant())
			{
				emitters.AddParameterIntConst(static_cast<FxConstant *>(argex)->GetValue().GetInt());
			}
			else
			{
				emitters.AddParameter(build, argex);
			}
		}
	}
	ArgList.DeleteAndClear();
	ArgList.ShrinkToFit();

	emitters.AddReturn(REGT_INT);
	return emitters.EmitCall(build);
}

//==========================================================================
//
//
//
//==========================================================================

FxClassDefaults::FxClassDefaults(FxExpression *X, const FScriptPosition &pos)
	: FxExpression(EFX_ClassDefaults, pos)
{
	obj = X;
}

FxClassDefaults::~FxClassDefaults()
{
	SAFE_DELETE(obj);
}


//==========================================================================
//
//
//
//==========================================================================

FxExpression *FxClassDefaults::Resolve(FCompileContext& ctx)
{
	CHECKRESOLVED();
	SAFE_RESOLVE(obj, ctx);
	assert(obj->ValueType->isRealPointer());
	ValueType = NewPointer(obj->ValueType->toPointer()->PointedType, true);
	return this;
}

//==========================================================================
//
//
//
//==========================================================================

ExpEmit FxClassDefaults::Emit(VMFunctionBuilder *build)
{
	ExpEmit ob = obj->Emit(build);
	ob.Free(build);
	ExpEmit meta(build, REGT_POINTER);
	build->Emit(OP_CLSS, meta.RegNum, ob.RegNum);
	build->Emit(OP_LP, meta.RegNum, meta.RegNum, build->GetConstantInt(myoffsetof(PClass, Defaults)));
	return meta;

}

//==========================================================================
//
//
//==========================================================================

FxGetDefaultByType::FxGetDefaultByType(FxExpression *self)
	:FxExpression(EFX_GetDefaultByType, self->ScriptPosition)
{
	Self = self;
}

FxGetDefaultByType::~FxGetDefaultByType()
{
	SAFE_DELETE(Self);
}

FxExpression *FxGetDefaultByType::Resolve(FCompileContext &ctx)
{
	SAFE_RESOLVE(Self, ctx);
	PClass *cls = nullptr;

	if (Self->ValueType == TypeString || Self->ValueType == TypeName)
	{
		if (Self->isConstant())
		{
			cls = FindActorClass(static_cast<FxConstant *>(Self)->GetValue().GetName());
			if (cls == nullptr)
			{
				ScriptPosition.Message(MSG_ERROR, "GetDefaultByType() requires an actor class type, but got %s", static_cast<FxConstant *>(Self)->GetValue().GetString().GetChars());
				delete this;
				return nullptr;
			}
			Self = new FxConstant(cls, NewClassPointer(cls), ScriptPosition);
		}
		else
		{
			// this is the ugly case. We do not know what we have and cannot do proper type casting.
			// For now error out and let this case require explicit handling on the user side.
			ScriptPosition.Message(MSG_ERROR, "GetDefaultByType() requires an actor class type, but got %s", static_cast<FxConstant *>(Self)->GetValue().GetString().GetChars());
			delete this;
			return nullptr;
		}
	}
	else
	{
		auto cp = PType::toClassPointer(Self->ValueType);
		if (cp == nullptr || !cp->ClassRestriction->IsDescendantOf(NAME_Actor))
		{
			ScriptPosition.Message(MSG_ERROR, "GetDefaultByType() requires an actor class type");
			delete this;
			return nullptr;
		}
		cls = cp->ClassRestriction;
	}
	ValueType = NewPointer(cls, true);
	return this;
}

ExpEmit FxGetDefaultByType::Emit(VMFunctionBuilder *build)
{
	ExpEmit op = Self->Emit(build);
	op.Free(build);
	ExpEmit to(build, REGT_POINTER);
	if (op.Konst)
	{
		build->Emit(OP_LKP, to.RegNum, op.RegNum);
		op = to;
	}
	build->Emit(OP_LP, to.RegNum, op.RegNum, build->GetConstantInt(myoffsetof(PClass, Defaults)));
	return to;
}


//==========================================================================
//
// Symbolic state labels.
// Conversion will not happen inside the compiler anymore because it causes
// just too many problems.
//
//==========================================================================

// [rc4l] A class's own states, as the engine built them from its States block, or none without an engine.
static FState *OwnStates(PClass *cls, int *count)
{
	*count = 0;
	return ActorCodegenHooks.OwnStates != nullptr ? ActorCodegenHooks.OwnStates(cls, count) : nullptr;
}

FxExpression *FxStateByIndex::Resolve(FCompileContext &ctx)
{
	CHECKRESOLVED();
	ABORT(ctx.Class);
	auto vclass = PType::toClass(ctx.Class);
	assert(vclass != nullptr);
	auto aclass = ValidateActor(vclass->Descriptor);

	// This expression type can only be used from actors, for everything else it has already produced a compile error.
	int count;
	FState *states = aclass != nullptr ? OwnStates(aclass, &count) : nullptr;

	if (states == nullptr || count <= (int)index)
	{
		ScriptPosition.Message(MSG_ERROR, "%s: Attempt to jump to non existing state index %d",
			ctx.Class->TypeName.GetChars(), index);
		delete this;
		return nullptr;
	}
	int symlabel = StateLabels.AddPointer(ActorCodegenHooks.StateAt(states, index));
	FxExpression *x = new FxConstant(symlabel, ScriptPosition);
	x->ValueType = TypeStateLabel;
	delete this;
	return x;
}

//==========================================================================
//
//
//
//==========================================================================

FxRuntimeStateIndex::FxRuntimeStateIndex(FxExpression *index)
: FxExpression(EFX_RuntimeStateIndex, index->ScriptPosition), Index(index)
{
	ValueType = TypeStateLabel;
}

FxRuntimeStateIndex::~FxRuntimeStateIndex()
{
	SAFE_DELETE(Index);
}

FxExpression *FxRuntimeStateIndex::Resolve(FCompileContext &ctx)
{
	CHECKRESOLVED();
	SAFE_RESOLVE(Index, ctx);

	if (!Index->IsNumeric())
	{
		ScriptPosition.Message(MSG_ERROR, "Numeric type expected");
		delete this;
		return nullptr;
	}
	else if (Index->isConstant())
	{
		int index = static_cast<FxConstant *>(Index)->GetValue().GetInt();
		if (index < 0 || (index == 0 && !ctx.FromDecorate))
		{
			ScriptPosition.Message(MSG_ERROR, "State index must be positive");
			delete this;
			return nullptr;
		}
		else if (index == 0)
		{
			int symlabel = StateLabels.AddPointer(nullptr);
			auto x = new FxConstant(symlabel, ScriptPosition);
			delete this;
			x->ValueType = TypeStateLabel;
			return x;
		}
		else
		{
			auto x = new FxStateByIndex(ctx.StateIndex + index, ScriptPosition);
			delete this;
			return x->Resolve(ctx);
		}
	}
	else if (Index->ValueType->GetRegType() != REGT_INT)
	{ // Float.
		Index = new FxIntCast(Index, ctx.FromDecorate);
		SAFE_RESOLVE(Index, ctx);
	}

	auto vclass = PType::toClass(ctx.Class);
	assert(vclass != nullptr);
	auto aclass = ValidateActor(vclass->Descriptor);
	int count;
	FState *states = aclass != nullptr ? OwnStates(aclass, &count) : nullptr;
	if (states == nullptr || count <= ctx.StateIndex)
	{
		ScriptPosition.Message(MSG_ERROR, "%s: Attempt to jump to non existing state index %d", ctx.Class->TypeName.GetChars(), ctx.StateIndex);
		delete this;
		return nullptr;
	}

	symlabel = StateLabels.AddPointer(ActorCodegenHooks.StateAt(states, ctx.StateIndex));
	ValueType = TypeStateLabel;
	return this;
}

ExpEmit FxRuntimeStateIndex::Emit(VMFunctionBuilder *build)
{
	ExpEmit out = Index->Emit(build);
	// out = (clamp(Index, 0, 32767) << 16) | symlabel | 0x80000000;  0x80000000 is here to make it negative.
	build->Emit(OP_MAX_RK, out.RegNum, out.RegNum, build->GetConstantInt(0));
	build->Emit(OP_MIN_RK, out.RegNum, out.RegNum, build->GetConstantInt(32767));
	build->Emit(OP_SLL_RI, out.RegNum, out.RegNum, 16);
	build->Emit(OP_OR_RK, out.RegNum, out.RegNum, build->GetConstantInt(symlabel|0x80000000));
	return out;
}

//==========================================================================
//
//
//
//==========================================================================

FxMultiNameState::FxMultiNameState(const char *_statestring, const FScriptPosition &pos, PClass *checkclass)
	:FxExpression(EFX_MultiNameState, pos)
{
	FName scopename = NAME_None;
	FString statestring = _statestring;
	auto scopeindex = statestring.IndexOf("::");

	if (scopeindex >= 0)
	{
		scopename = FName(statestring.GetChars(), scopeindex, false);
		statestring = statestring.Right((ptrdiff_t)statestring.Len() - scopeindex - 2);
	}
	names = StateNameList(statestring.GetChars());
	names.Insert(0, scopename);
	scope = checkclass;
}

//==========================================================================
//
//
//
//==========================================================================

FxExpression *FxMultiNameState::Resolve(FCompileContext &ctx)
{
	CHECKRESOLVED();
	ABORT(ctx.Class);
	int symlabel;

	auto vclass = PType::toClass(ctx.Class);
	//assert(vclass != nullptr);
	auto clstype = vclass == nullptr? nullptr : ValidateActor(vclass->Descriptor);

	if (names[0] == NAME_None)
	{
		scope = nullptr;
	}
	else if (clstype == nullptr)
	{
		// not in an actor, so any further checks are pointless.
		ScriptPosition.Message(MSG_ERROR, "'%s' is not an ancestor of '%s'", names[0].GetChars(), ctx.Class->TypeName.GetChars());
		delete this;
		return nullptr;
	}
	else if (names[0] == NAME_Super)
	{
		scope = ValidateActor(clstype->ParentClass);
	}
	else
	{
		scope = FindActorClass(names[0]);
		if (scope == nullptr)
		{
			ScriptPosition.Message(MSG_ERROR, "Unknown class '%s' in state label", names[0].GetChars());
			delete this;
			return nullptr;
		}
		else if (!scope->IsAncestorOf(clstype))
		{
			ScriptPosition.Message(MSG_ERROR, "'%s' is not an ancestor of '%s'", names[0].GetChars(), ctx.Class->TypeName.GetChars());
			delete this;
			return nullptr;
		}
	}
	if (scope != nullptr)
	{
		FState *destination = nullptr;
		// If the label is class specific we can resolve it right here
		if (names[1] != NAME_None)
		{
			destination = ActorCodegenHooks.FindState != nullptr ? ActorCodegenHooks.FindState(scope, names.Size()-1, &names[1], false) : nullptr;
			if (destination == nullptr)
			{
				ScriptPosition.Message(MSG_OPTERROR, "Unknown state jump destination");
				/* lax */
				return this;
			}
		}
		symlabel = StateLabels.AddPointer(destination);
	}
	else
	{
		names.Delete(0);
		symlabel = StateLabels.AddNames(names);
	}
	FxExpression *x = new FxConstant(symlabel, ScriptPosition);
	x->ValueType = TypeStateLabel;
	delete this;
	return x;
}


//==========================================================================
//
// FxCastForEachLoop
//
//==========================================================================


class FxCastForEachLoop : public FxTypedForEachLoop
{
public:
	using FxTypedForEachLoop::FxTypedForEachLoop;

	FxExpression *Resolve(FCompileContext&);
	//ExpEmit Emit(VMFunctionBuilder *build); This node is transformed, so it won't ever be emitted itself
};

FxExpression *FxCastForEachLoop::Resolve(FCompileContext &ctx)
{
	CHECKRESOLVED();
	SAFE_RESOLVE(Expr, ctx);

	if(varName == NAME_None)
	{
		ScriptPosition.Message(MSG_ERROR, "missing var for foreach(Type var : it )");
		delete this;
		return nullptr;
	}

	PType * varType = nullptr;
	PClass * itType = ((PObjectPointer*)Expr->ValueType)->PointedClass();

	FName fieldName = NAME_None;

	if(itType->TypeName == NAME_ActorIterator)
	{
		fieldName = "Actor";
	}
	else if(itType->TypeName == NAME_ThinkerIterator)
	{
		fieldName = "Thinker";
	}
	else if (itType->TypeName == NAME_BehaviorIterator)
	{
		fieldName = "Behavior";
	}
	else
	{
		ScriptPosition.Message(MSG_ERROR, "foreach(Type var : it ) - 'it' must be an actor or thinker iterator, but is a %s",Expr->ValueType->DescriptiveName());
		delete this;
		return nullptr;
	}

	if(className != NAME_None)
	{
		fieldName = className;
	}

	PClass * varTypeClass = PClass::FindClass(fieldName);
	// [rc4l] A class the engine lacks has no VM type to cast to, which UZDoom would dereference.
	varType = varTypeClass != nullptr ? varTypeClass->VMType : nullptr;

	if(!varType)
	{
		ScriptPosition.Message(MSG_ERROR, "foreach(Type var : it ) - could not find class '%s'",className.GetChars());
		delete this;
		return nullptr;
	}

	varType = NewPointer(varType, false);

	/*
	{
	CastType var;
	ActorIterator|ThinkerIterator @it = expr;
	while(var = CastType(@it.Next()))
	body
	}
	*/

	auto block = new FxCompoundStatement(ScriptPosition);

	block->Add(new FxLocalVariableDeclaration(varType, varName, nullptr, 0, ScriptPosition));

	block->Add(new FxLocalVariableDeclaration(Expr->ValueType, "@it", Expr, 0, ScriptPosition));

	FxExpression * nextCallCast = new FxMemberFunctionCall(new FxIdentifier("@it", ScriptPosition), "Next", {}, ScriptPosition);

	if(className != NAME_None)
	{
		nextCallCast = new FxDynamicCast(varTypeClass, nextCallCast);
	}

	block->Add(new FxWhileLoop(new FxAssign(new FxIdentifier(varName, ScriptPosition), nextCallCast), Code, ScriptPosition));

	Expr = Code = nullptr;
	delete this;
	return block->Resolve(ctx);
}



//==========================================================================
//
// FxBlockIteratorForEachLoop
//
//==========================================================================

class FxBlockIteratorForEachLoop : public FxThreeArgForEachLoop
{
public:
	using FxThreeArgForEachLoop::FxThreeArgForEachLoop;

	FxExpression *Resolve(FCompileContext&);
	//ExpEmit Emit(VMFunctionBuilder *build); This node is transformed, so it won't ever be emitted itself
};

FxExpression *FxBlockIteratorForEachLoop::Resolve(FCompileContext &ctx)
{
	CHECKRESOLVED();
	SAFE_RESOLVE(BlockIteratorExpr, ctx);


	if(!(BlockIteratorExpr->ValueType->isObjectPointer()))
	{
		ScriptPosition.Message(MSG_ERROR, "foreach( v, p, f : b ) - 'b' must be a block things or block lines iterator, but is a %s",BlockIteratorExpr->ValueType->DescriptiveName());
		delete this;
		return nullptr;
	}
	else if(varVarName == NAME_None)
	{
		ScriptPosition.Message(MSG_ERROR, "missing var for foreach( v, p, f : b )");
		delete this;
		return nullptr;
	}

	PType * varType = nullptr;
	PClass * itType = ((PObjectPointer*)BlockIteratorExpr->ValueType)->PointedClass();

	FName fieldName = NAME_None;

	if(itType->TypeName == NAME_BlockThingsIterator)
	{
		fieldName = "Thing";
	}
	else if(itType->TypeName == NAME_BlockLinesIterator)
	{
		fieldName = "CurLine";
	}
	else
	{
		ScriptPosition.Message(MSG_ERROR, "foreach( t, p, f : b ) - 'b' must be a block things or block lines iterator, but is a %s",BlockIteratorExpr->ValueType->DescriptiveName());
		delete this;
		return nullptr;
	}

	auto var = itType->FindSymbol(fieldName, false);
	if(var && var->IsKindOf(RUNTIME_CLASS(PField)))
	{
		varType = static_cast<PField*>(var)->Type;
	}

	/*
	{
	Line|Actor var;
	Vector3 pos;
	int flags;
	BlockLinesIterator|BlockThingsIterator @it = expr;
	while(@it.Next())
	{
	var = @it.CurLine|@it.Thing;
	pos = @it.position;
	flags = @it.portalflags;
	body
	}
	}
	*/

	auto block = new FxCompoundStatement(ScriptPosition);

	block->Add(new FxLocalVariableDeclaration(varType, varVarName, nullptr, 0, ScriptPosition));
	if(posVarName != NAME_None)
	{
		block->Add(new FxLocalVariableDeclaration(TypeVector3, posVarName, nullptr, 0, ScriptPosition));
	}
	if(flagsVarName != NAME_None)
	{
		block->Add(new FxLocalVariableDeclaration(TypeSInt32, flagsVarName, nullptr, 0, ScriptPosition));
	}

	block->Add(new FxLocalVariableDeclaration(BlockIteratorExpr->ValueType, "@it", BlockIteratorExpr, 0, ScriptPosition));

	auto inner_block = new FxCompoundStatement(ScriptPosition);

	inner_block->Add(new FxAssign(new FxIdentifier(varVarName, ScriptPosition), new FxMemberIdentifier(new FxIdentifier("@it", ScriptPosition), fieldName, ScriptPosition), true));
	if(posVarName != NAME_None)
	{
		inner_block->Add(new FxAssign(new FxIdentifier(posVarName, ScriptPosition), new FxMemberIdentifier(new FxIdentifier("@it", ScriptPosition), "position", ScriptPosition), true));
	}
	if(flagsVarName != NAME_None)
	{
		inner_block->Add(new FxAssign(new FxIdentifier(flagsVarName, ScriptPosition), new FxMemberIdentifier(new FxIdentifier("@it", ScriptPosition), "portalflags", ScriptPosition), true));
	}
	inner_block->Add(Code);

	block->Add(new FxWhileLoop(new FxMemberFunctionCall(new FxIdentifier("@it", ScriptPosition), "Next", {}, ScriptPosition), inner_block, ScriptPosition));

	BlockIteratorExpr = Code = nullptr;
	delete this;
	return block->Resolve(ctx);
}

//==========================================================================
//
// [rc4l] The foreach loops over UZDoom's iterators, answered through GameCodegenHooks.
//
//==========================================================================

static bool IsIterator(PType *vt, std::initializer_list<ENamedName> names)
{
	if (!vt->isObjectPointer()) return false;
	const FName cname = ((PObjectPointer*)vt)->PointedClass()->TypeName;
	for (ENamedName n : names) if (cname == n) return true;
	return false;
}

static bool IsDoomForEachLoop(FxForEachLoop * loop)
{
	return IsIterator(loop->Array->ValueType, { NAME_BlockLinesIterator, NAME_BlockThingsIterator, NAME_ActorIterator, NAME_ThinkerIterator, NAME_BehaviorIterator });
}

static FxExpression * ResolveDoomForEachLoop(FxForEachLoop * loop)
{
	FName cname = ((PObjectPointer*)loop->Array->ValueType)->PointedClass()->TypeName;
	assert(loop->Array->ValueType->isObjectPointer());
	if(cname == NAME_BlockLinesIterator || cname == NAME_BlockThingsIterator)
	{
		auto blockIt = new FxBlockIteratorForEachLoop(loop->loopVarName, NAME_None, NAME_None, loop->Array, loop->Code, loop->ScriptPosition);
		loop->Array = loop->Code = nullptr;
		delete loop;
		return blockIt;
	}
	else if(cname == NAME_ActorIterator || cname == NAME_ThinkerIterator || cname == NAME_BehaviorIterator)
	{
		auto castIt = new FxCastForEachLoop(NAME_None, loop->loopVarName, loop->Array, loop->Code, loop->ScriptPosition);
		loop->Array = loop->Code = nullptr;
		delete loop;
		return castIt;
	}
	else
	{
		delete loop;
		return nullptr;
	}
}

static bool IsDoomTwoArgForEachLoop(FxTwoArgForEachLoop * loop)
{
	return IsIterator(loop->MapExpr->ValueType, { NAME_BlockLinesIterator, NAME_BlockThingsIterator });
}

static FxExpression * ResolveDoomTwoArgForEachLoop(FxTwoArgForEachLoop * loop)
{
	auto blockIt = new FxBlockIteratorForEachLoop(loop->keyVarName, loop->valueVarName, NAME_None, loop->MapExpr, loop->Code, loop->ScriptPosition);
	loop->MapExpr = loop->Code = nullptr;
	delete loop;
	return blockIt;
}

static bool IsDoomThreeArgForEachLoop(FxThreeArgForEachLoop * loop)
{
	return IsIterator(loop->BlockIteratorExpr->ValueType, { NAME_BlockLinesIterator, NAME_BlockThingsIterator });
}

static FxExpression * ResolveDoomThreeArgForEachLoop(FxThreeArgForEachLoop * loop)
{
	auto blockIt = new FxBlockIteratorForEachLoop(loop->varVarName, loop->posVarName, loop->flagsVarName, loop->BlockIteratorExpr, loop->Code, loop->ScriptPosition);
	loop->BlockIteratorExpr = loop->Code = nullptr;
	delete loop;
	return blockIt;
}

static bool IsDoomTypedForEachLoop(FxTypedForEachLoop * loop)
{
	return IsIterator(loop->Expr->ValueType, { NAME_ActorIterator, NAME_ThinkerIterator, NAME_BehaviorIterator });
}

static FxExpression * ResolveDoomTypedForEachLoop(FxTypedForEachLoop * loop)
{
	FxExpression * castIt = new FxCastForEachLoop(loop->className, loop->varName, loop->Expr, loop->Code, loop->ScriptPosition);
	loop->Expr = loop->Code = nullptr;
	delete loop;
	return castIt;
}

//==========================================================================
//
// [rc4l] UZDoom's BuiltinNewDoom refuses what must be spawned, then makes the object as BuiltinNew does.
//
//==========================================================================

DObject *BuiltinNew(PClass *cls, int outerside, int backwardscompatible);

static DObject *BuiltinNewDoom(PClass *cls, int outerside, int backwardscompatible)
{
	// Creating actors here must be outright prohibited,
	if (cls != nullptr && cls->IsDescendantOf(NAME_Actor))
	{
		ThrowAbortException(X_OTHER, "Cannot create actors with 'new'. Use Actor.Spawn instead.");
		return nullptr;
	}
	if (cls != nullptr && cls->IsDescendantOf(NAME_VisualThinker)) // Same for VisualThinkers.
	{
		ThrowAbortException(X_OTHER, "Cannot create VisualThinker or inheriting classes with 'new'. Use 'VisualThinker.Spawn' instead.");
		return nullptr;
	}
	// These don't make sense without an owning Actor so don't allow creating them.
	if (cls != nullptr && cls->IsDescendantOf(NAME_Behavior))
	{
		ThrowAbortException(X_OTHER, "Behaviors must be added to existing Actors and cannot be created with 'new'");
		return nullptr;
	}
	return BuiltinNew(cls, outerside, backwardscompatible);
}

DEFINE_ACTION_FUNCTION_NATIVE(DObject, BuiltinNewDoom, BuiltinNewDoom)
{
	PARAM_PROLOGUE;
	PARAM_CLASS(cls, DObject);
	PARAM_INT(outerside);
	PARAM_INT(compatible);
	ACTION_RETURN_OBJECT(BuiltinNewDoom(cls, outerside, compatible));
}

//==========================================================================
//
//
//
//==========================================================================

void SetDoomCompileEnvironment()
{
	compileEnvironment.SpecialTypeCast = CustomTypeCast;
	compileEnvironment.CheckForCustomAddition = CheckForCustomAddition;
	compileEnvironment.CheckSpecialIdentifier = CheckForDefault;
	compileEnvironment.CheckSpecialGlobalIdentifier = CheckForLineSpecial;
	compileEnvironment.ResolveSpecialIdentifier = ResolveForDefault;
	compileEnvironment.CheckSpecialMember = CheckForMemberDefault;
	compileEnvironment.ResolveSpecialFunction = AJumpProcessing;
	compileEnvironment.CheckCustomGlobalFunctions = ResolveGlobalCustomFunction;
	compileEnvironment.CustomBuiltinNew = "BuiltinNewDoom";

	GameCodegenHooks.AllowVirtual = ShouldAllowDoomVirtual;
	GameCodegenHooks.IsForEach = IsDoomForEachLoop;
	GameCodegenHooks.ResolveForEach = ResolveDoomForEachLoop;
	GameCodegenHooks.TwoArgTypeNames = "a BlockLinesIterator, a BlockThingsIterator,";
	GameCodegenHooks.IsTwoArg = IsDoomTwoArgForEachLoop;
	GameCodegenHooks.ResolveTwoArg = ResolveDoomTwoArgForEachLoop;
	GameCodegenHooks.ThreeArgTypeNames = "a BlockLinesIterator or a BlockThingsIterator";
	GameCodegenHooks.IsThreeArg = IsDoomThreeArgForEachLoop;
	GameCodegenHooks.ResolveThreeArg = ResolveDoomThreeArgForEachLoop;
	GameCodegenHooks.TypedTypeNames = "an ActorIterator or a ThinkerIterator";
	GameCodegenHooks.IsTyped = IsDoomTypedForEachLoop;
	GameCodegenHooks.ResolveTyped = ResolveDoomTypedForEachLoop;
}

} // namespace zs
