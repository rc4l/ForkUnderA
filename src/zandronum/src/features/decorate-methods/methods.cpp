// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/methods.h"

#include <cstddef>
#include <vector>

#include "actor.h"
#include "cmdlib.h"
#include "i_system.h"
#include "info.h"
#include "s_sound.h"
#include "tarray.h"
#include "v_palette.h"
#include "v_video.h"
#include "thingdef/thingdef.h"
#include "features/decorate-methods/methodtable.h"
#include "features/decorate-methods/computation/methodnoops_compute.h"
#include "features/decorate-methods/computation/methods_compute.h"
#include "features/decorate-methods/computation/methodsig_compute.h"

namespace zx { namespace decoratemethods {

ExpVal IntResult(int v)
{
	ExpVal r;
	r.Type = VAL_Int;
	r.Int = v;
	return r;
}

ExpVal BoolResult(bool v)
{
	return IntResult(v ? 1 : 0);
}

ExpVal FloatResult(double v)
{
	ExpVal r;
	r.Type = VAL_Float;
	r.Float = v;
	return r;
}

ExpVal ObjectResult(const void *v)
{
	ExpVal r;
	r.Type = VAL_Object;
	r.pointer = const_cast<void *>(v);
	return r;
}

ExpVal StateResult(FState *v)
{
	ExpVal r;
	r.Type = VAL_State;
	r.pointer = v;
	return r;
}

ExpVal NameResult(FName v)
{
	ExpVal r;
	r.Type = VAL_Name;
	r.Int = v;
	return r;
}

ExpVal StringResult(const char *v)
{
	ExpVal r;
	r.Type = VAL_String;
	r.Int = 0;
	r.String = v != NULL ? v : "";
	return r;
}

ExpVal ClassResult(const PClass *v)
{
	ExpVal r;
	r.Type = VAL_Class;
	r.pointer = const_cast<PClass *>(v);
	return r;
}

AActor *AwakeActor(AActor *actor)
{
	if (actor != NULL)
		actor->WakeResting();
	return actor;
}

FState *MethodArgs::State(AActor *self, unsigned i, bool exact) const
{
	if (v[i].Type == VAL_State)
		return v[i].GetState();
	const FString label = v[i].GetString();
	if (label.IsEmpty() || label.CompareNoCase("None") == 0 || self == NULL)
		return NULL;
	return self->GetClass()->ActorInfo->FindStateByString(label.GetChars(), exact);
}

namespace {

const MethodTable *const kTables[] = {
	&kValueMethods,
	&kQueryMethods,
	&kInventoryMethods,
	&kActorMethods,
	&kSpawnMethods,
	&kActorDataMethods,
};

// [Doruk-Aksoy] A method with no body loads and does nothing, giving its kind's zero.
struct Method
{
	MethodBody body;
	MethodSignature sig;
};

struct Registry
{
	std::vector<Method> methods;
	TMap<FName, unsigned> byName;
};

// [Doruk-Aksoy] A declaration DECORATE could not call, or a name listed twice, is this feature's own mistake.
void Register(Registry &registry, const char *declaration, MethodBody body)
{
	Method m;
	m.body = body;
	m.sig = ComputeMethodSignature(declaration);
	if (!m.sig.ok || !ComputeCallableFromDecorate(m.sig) || m.sig.params.size() > kMaxMethodArgs)
		I_Error("decorate-methods: '%s' is no DECORATE method (%s)", declaration, m.sig.error.c_str());
	const FName name(m.sig.name.c_str());
	if (registry.byName.CheckKey(name) != NULL)
		I_Error("decorate-methods: '%s' is listed twice", m.sig.name.c_str());
	registry.byName[name] = unsigned(registry.methods.size());
	registry.methods.push_back(m);
}

// [Doruk-Aksoy] Every table's declarations and those that do nothing, parsed once.
const Registry &GetRegistry()
{
	static Registry registry;
	static bool built = false;
	if (built)
		return registry;
	built = true;
	for (const MethodTable *table : kTables)
	{
		for (size_t i = 0; i < table->count; i++)
			Register(registry, table->entries[i].declaration, table->entries[i].body);
	}
	size_t noOps = 0;
	const char *const *noOpDeclarations = ComputeNoOpMethodDeclarations(&noOps);
	for (size_t i = 0; i < noOps; i++)
		Register(registry, noOpDeclarations[i], NULL);
	return registry;
}

const Method *FindMethod(FName name)
{
	const Registry &registry = GetRegistry();
	const unsigned *index = registry.byName.CheckKey(name);
	return index != NULL ? &registry.methods[*index] : NULL;
}

const MethodParam *ParamOf(FName name, unsigned index)
{
	const Method *m = FindMethod(name);
	return m != NULL && index < m->sig.params.size() ? &m->sig.params[index] : NULL;
}

ExpVal Zero(ExpValType type)
{
	ExpVal r;
	r.pointer = NULL;
	r.Type = type;
	return r;
}

// [Doruk-Aksoy] A word's colour, as a colour parameter of an action function reads it.
int ColorOf(const FString &text)
{
	if (text.CompareNoCase("none") == 0)
		return -1;
	if (text.IsEmpty())
		return 0;
	const int c = V_GetColor(NULL, text.GetChars());
	return MAKEARGB(1, RPART(c), GPART(c), BPART(c));
}

const PClass *ClassNamed(const std::string &name)
{
	const PClass *cls = PClass::FindClass(name.c_str());
	return cls != NULL ? cls : RUNTIME_CLASS(AActor);
}

// [Doruk-Aksoy] A word or default given as text, made the value a parameter of this kind holds.
ExpVal FromText(const MethodParam &p, const FString &text)
{
	ExpVal r;
	switch (p.kind)
	{
	case kKindSound:
		r.Type = VAL_Sound;
		r.Int = S_FindSound(text.GetChars());
		return r;
	case kKindColor:
		r.Type = VAL_Color;
		r.Int = ColorOf(text);
		return r;
	case kKindClass:
		r.Type = VAL_Class;
		r.pointer = text.IsEmpty() || text.CompareNoCase("None") == 0 ? NULL : const_cast<PClass *>(PClass::FindClass(text.GetChars()));
		return r;
	case kKindString:
		r.Type = VAL_String;
		r.String = text;
		return r;
	default:
		r.Type = VAL_Name;
		r.Int = FName(text.GetChars());
		r.String = text;
		return r;
	}
}

// [Doruk-Aksoy] A class an argument names before DECORATE defines it, which CheckLateClasses judges once every class exists.
struct LateClass
{
	FName name;
	const PClass *dest;
	FScriptPosition pos;
};
std::vector<LateClass> g_lateClasses;

// [Doruk-Aksoy] Such a class, looked up when the call first runs, as UZDoom resolves an argument after every class is declared.
class FxLateClass : public FxExpression
{
	FName Name;
	const PClass *Dest;
	const PClass *Found;
	bool Looked;

public:
	FxLateClass(FName name, const PClass *dest, const FScriptPosition &pos)
	: FxExpression(pos), Name(name), Dest(dest), Found(NULL), Looked(false)
	{
		ValueType = dest;
		isresolved = true;
		const LateClass late = { name, dest, pos };
		g_lateClasses.push_back(late);
	}

	ExpVal EvalExpression(AActor *)
	{
		if (!Looked)
		{
			const PClass *cls = PClass::FindClass(Name);
			Found = ComputeLateClassVerdict(cls != NULL, cls != NULL && cls->IsDescendantOf(Dest)) == kLateKnown ? cls : NULL;
			Looked = true;
		}
		return ClassResult(Found);
	}
};

class FxMethodCall : public FxGlobalFunctionCall
{
	const Method *M;
	ExpVal Defaults[kMaxMethodArgs];

	// [Doruk-Aksoy] An argument made the kind its parameter takes, or NULL after an error.
	FxExpression *Coerce(FxExpression *x, const MethodParam &p, unsigned i, FCompileContext &ctx)
	{
		const int t = x->ValueType.Type;
		const bool constantText = x->isConstant() && (t == VAL_Name || t == VAL_String);
		const char *wanted = NULL;
		switch (p.kind)
		{
		case kKindBool:
			if (x->ValueType.isNumeric() || x->ValueType.isPointer())
				return x;
			wanted = "a number";
			break;
		case kKindInt:
		case kKindFloat:
			if (x->ValueType.isNumeric())
				return x;
			wanted = "a number";
			break;
		case kKindName:
		case kKindString:
			if (t == VAL_Name || t == VAL_String)
				return x;
			wanted = "a name";
			break;
		case kKindSound:
		case kKindColor:
			if (t == (p.kind == kKindSound ? VAL_Sound : VAL_Color))
				return x;
			if (constantText)
			{
				FxExpression *made = new FxConstant(FromText(p, x->EvalExpression(NULL).GetString()), x->ScriptPosition);
				delete x;
				return made;
			}
			wanted = p.kind == kKindSound ? "a sound" : "a colour";
			break;
		case kKindClass:
			if (t == VAL_Class)
				return x;
			if (t == VAL_Name && x->isConstant() && x->EvalExpression(NULL).GetName() != NAME_None && PClass::FindClass(x->EvalExpression(NULL).GetName()) == NULL)
			{
				// [Doruk-Aksoy] A class DECORATE has not reached yet, so a mod may name its items before it defines them.
				FxExpression *late = new FxLateClass(x->EvalExpression(NULL).GetName(), ClassNamed(p.typeName), x->ScriptPosition);
				delete x;
				return late;
			}
			if (t == VAL_Name)
				return (new FxClassTypeCast(ClassNamed(p.typeName), x))->Resolve(ctx);
			wanted = "a class name";
			break;
		case kKindStateLabel:
			if (t == VAL_State || t == VAL_Name || t == VAL_String)
				return x;
			wanted = "a state label";
			break;
		default:
			wanted = "something DECORATE cannot give";
			break;
		}
		ScriptPosition.Message(MSG_ERROR, "%s expects %s for parameter %u", Name.GetChars(), wanted, i + 1);
		delete x;
		return NULL;
	}

	// [Doruk-Aksoy] A parameter's default as a value, false after an error.
	bool DefaultOf(const MethodParam &p, ExpVal *out)
	{
		switch (p.defaultKind)
		{
		case kDefaultNumber:
			*out = p.kind == kKindFloat ? FloatResult(p.number) : IntResult(int(p.number));
			return true;
		case kDefaultText:
			*out = FromText(p, p.text.c_str());
			return true;
		case kDefaultNull:
			*out = Zero(p.kind == kKindClass ? VAL_Class : p.kind == kKindStateLabel || p.kind == kKindState ? VAL_State : VAL_Object);
			return true;
		case kDefaultConstant:
		{
			// [Doruk-Aksoy] Actor's own constants, so a mod's class constant of the same name cannot change a default.
			FCompileContext ctx(RUNTIME_CLASS(AActor), true);
			FxExpression *x = (new FxIdentifier(FName(p.text.c_str()), ScriptPosition))->Resolve(ctx);
			if (x == NULL || !x->isConstant())
			{
				delete x;
				ScriptPosition.Message(MSG_ERROR, "%s: no constant %s for its default", Name.GetChars(), p.text.c_str());
				return false;
			}
			*out = x->EvalExpression(NULL);
			delete x;
			return true;
		}
		default:
			*out = Zero(VAL_Int);
			return true;
		}
	}

public:
	FxMethodCall(FName name, FArgumentList *args, const FScriptPosition &pos, const Method *m)
	: FxGlobalFunctionCall(name, args, pos), M(m)
	{
	}

	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		// [Kaori-Chani] A method reads or changes what a mirror lacks, for StateParams' mark.
		if (M->body != NULL)	// [Doruk-Aksoy] One that does nothing reads nothing.
			FxNoteMethodCallResolve();
		const MethodSignature &sig = M->sig;
		if (!ResolveArgs(ctx, unsigned(ComputeMethodMinArgs(sig)), unsigned(ComputeMethodMaxArgs(sig)), false))
			return NULL;
		const unsigned count = ArgList != NULL ? ArgList->Size() : 0;
		for (unsigned i = 0; i < count; i++)
		{
			FxExpression *x = Coerce((*ArgList)[i], sig.params[i], i, ctx);
			(*ArgList)[i] = x;
			if (x == NULL)
			{
				delete this;
				return NULL;
			}
		}
		for (unsigned i = count; i < sig.params.size(); i++)
		{
			if (!DefaultOf(sig.params[i], &Defaults[i]))
			{
				delete this;
				return NULL;
			}
		}
		switch (sig.result)
		{
		case kKindFloat: ValueType = VAL_Float; break;
		case kKindName: ValueType = VAL_Name; break;
		case kKindString: ValueType = VAL_String; break;
		case kKindSound: ValueType = VAL_Sound; break;
		case kKindColor: ValueType = VAL_Color; break;
		case kKindState: ValueType = VAL_State; break;
		case kKindClass:
			ValueType = ClassNamed(sig.resultType);
			break;
		case kKindObject:
			ValueType = ClassNamed(sig.resultType);
			ValueType.Type = VAL_Object;
			break;
		default: ValueType = VAL_Int; break;
		}
		return this;
	}

	ExpVal EvalExpression(AActor *self)
	{
		if (self == NULL)
			return Zero(ExpValType(ValueType.Type));
		MethodArgs a;
		const unsigned count = ArgList != NULL ? ArgList->Size() : 0;
		for (unsigned i = 0; i < M->sig.params.size(); i++)
			a.v[i] = i < count ? (*ArgList)[i]->EvalExpression(self) : Defaults[i];
		return M->body != NULL ? M->body(self, a) : Zero(ExpValType(ValueType.Type));
	}
};

} // namespace

int CheckLateClasses()
{
	int errors = 0;
	for (const LateClass &late : g_lateClasses)
	{
		const PClass *cls = PClass::FindClass(late.name);
		switch (ComputeLateClassVerdict(cls != NULL, cls != NULL && cls->IsDescendantOf(late.dest)))
		{
		case kLateUnknown:
			late.pos.Message(MSG_WARNING, "Unknown class name '%s' of type '%s'", late.name.GetChars(), late.dest->TypeName.GetChars());
			break;
		case kLateIncompatible:
			late.pos.Message(MSG_ERROR, "class '%s' is not compatible with '%s'", late.name.GetChars(), late.dest->TypeName.GetChars());
			errors++;
			break;
		default:
			break;
		}
	}
	g_lateClasses.clear();
	return errors;
}

bool IsMethodName(FName name)
{
	return FindMethod(name) != NULL;
}

bool IsVoidMethod(FName name)
{
	const Method *m = FindMethod(name);
	return m != NULL && m->sig.result == kKindVoid;
}

bool ArgumentIsWord(FName name, unsigned index)
{
	const Method *m = FindMethod(name);
	return m != NULL && ComputeArgumentIsWord(m->sig, index);
}

bool ArgumentIsStateLabel(FName name, unsigned index)
{
	const MethodParam *p = ParamOf(name, index);
	return p != NULL && p->kind == kKindStateLabel;
}

FxExpression *CreateMethodCall(FName name, FArgumentList *args, const FScriptPosition &pos)
{
	const Method *m = FindMethod(name);
	return m != NULL ? new FxMethodCall(name, args, pos, m) : NULL;
}

}} // namespace zx::decoratemethods
