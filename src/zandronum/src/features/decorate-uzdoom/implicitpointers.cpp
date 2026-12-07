// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/implicitpointers.h"

#include "actor.h"

namespace zx { namespace decorateuzdoom {

ActionContext g_actionContext = { nullptr, nullptr, nullptr, kStateCallActor, 0 };

namespace {

// [Doruk-Aksoy] The name an implicit pointer has in messages.
const char *ImplicitName(ImplicitPointer which)
{
	return which == kImplicitInvoker ? "invoker" : which == kImplicitStateInfo ? "stateinfo" : "self";
}

// [Doruk-Aksoy] One of stateinfo's numeric fields, read from the running action's context.
class FxStateInfoField : public FxExpression
{
	StateInfoField field;
public:
	FxStateInfoField(StateInfoField f, const FScriptPosition &pos) : FxExpression(pos), field(f)
	{
		ValueType = VAL_Int;
		isresolved = true;
	}
	ExpVal EvalExpression(AActor *self)
	{
		const ActionContext context = ComputeContextFor(g_actionContext, self);
		ExpVal ret;
		ret.Type = VAL_Int;
		ret.Int = field == kStateInfoStateType ? context.stateType : context.pspIndex;
		return ret;
	}
};

// [Doruk-Aksoy] base.member before it resolves, as only then is the class whose variables it names known.
class FxImplicitMember : public FxExpression
{
	FxImplicitPointer *base;
	FName member;
public:
	FxImplicitMember(FxImplicitPointer *b, FName m, const FScriptPosition &pos) : FxExpression(pos), base(b), member(m) {}
	~FxImplicitMember() { SAFE_DELETE(base); }

	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		FxExpression *x = NULL;
		switch (base->which)
		{
		case kImplicitSelf:
			// [Doruk-Aksoy] self.x is x, with the same warning where self is the player of a weapon's state.
			x = new FxIdentifier(member, ScriptPosition);
			break;

		case kImplicitStateInfo:
		{
			const StateInfoField field = ComputeStateInfoField(member.GetChars());
			if (field == kStateInfoNone)
				ScriptPosition.Message(MSG_ERROR, "stateinfo has no field '%s'; mStateType and mPSPIndex can be read", member.GetChars());
			else
				x = new FxStateInfoField(field, ScriptPosition);
			break;
		}

		default:
			x = ResolveInvokerMember(ctx);
			break;
		}
		delete this;
		return x != NULL ? x->Resolve(ctx) : NULL;
	}

private:
	// [Doruk-Aksoy] A variable or constant of the class whose state this is, read from the invoker, checked as it runs since another class's state may jump here.
	FxExpression *ResolveInvokerMember(FCompileContext &ctx)
	{
		PSymbol *const sym = ctx.cls != NULL ? ctx.cls->Symbols.FindSymbol(member, true) : NULL;
		if (sym != NULL && sym->SymbolType == SYM_Const)
			return FxConstant::MakeConstant(sym, ScriptPosition);
		if (sym == NULL || sym->SymbolType != SYM_Variable)
		{
			ScriptPosition.Message(MSG_ERROR, "'%s' is not a variable of %s", member.GetChars(), ctx.cls != NULL ? ctx.cls->TypeName.GetChars() : "invoker");
			return NULL;
		}
		FxExpression *const object = base->Resolve(ctx);
		base = NULL;
		if (object == NULL)
			return NULL;
		const PClass *const ownerCheck = RUNTIME_CLASS(AActor)->Symbols.FindSymbol(member, true) == NULL ? ctx.cls : NULL;
		return new FxClassMember(object, static_cast<PSymbolVariable *>(sym), ScriptPosition, ownerCheck);
	}
};

} // namespace

FxExpression *FxImplicitPointer::Resolve(FCompileContext &ctx)
{
	CHECKRESOLVED();
	if (ctx.cls == NULL)
	{
		ScriptPosition.Message(MSG_ERROR, "%s used outside of an actor", ImplicitName(which));
		delete this;
		return NULL;
	}
	if (which == kImplicitSelf)
	{
		FxExpression *const self = new FxSelf(ScriptPosition);
		delete this;
		return self->Resolve(ctx);
	}
	ValueType = ctx.cls;
	ValueType.Type = VAL_Object;
	if (which == kImplicitStateInfo)
		ValueType.ClassType = NULL;
	return this;
}

ExpVal FxImplicitPointer::EvalExpression(AActor *self)
{
	const ActionContext context = ComputeContextFor(g_actionContext, self);
	ExpVal ret;
	ret.Type = VAL_Object;
	ret.pointer = const_cast<void *>(which == kImplicitInvoker ? context.invoker : context.state);
	return ret;
}

FxExpression *CreateImplicitPointer(FName identifier, const FScriptPosition &pos)
{
	const ImplicitPointer which = ComputeImplicitPointer(identifier.GetChars());
	return which != kImplicitNone ? new FxImplicitPointer(which, pos) : NULL;
}

FxExpression *CreateSelfPointer(const FScriptPosition &pos)
{
	return new FxImplicitPointer(kImplicitSelf, pos);
}

FxExpression *CreateImplicitMember(FxExpression *base, FName member, const FScriptPosition &pos)
{
	FxImplicitPointer *const pointer = base->AsImplicitPointer();
	if (pointer == NULL)
	{
		pos.Message(MSG_ERROR, "'.%s' follows only self, invoker or stateinfo", member.GetChars());
		return base;
	}
	return new FxImplicitMember(pointer, member, pos);
}

}} // namespace zx::decorateuzdoom
