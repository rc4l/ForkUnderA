// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] UZDoom's anonymous functions (DECORATE { } blocks) on our evaluator: uzdoom@62afe5f0a9's thingdef_states.cpp ParseActions and the VM's statement semantics.

#include "features/decorate-blocks/blocks.h"
#include "features/decorate-blocks/computation/blocks_compute.h"
#include "features/decorate-blocks/fieldwrites.h"
#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"
#include "features/decorate-uzdoom/decorateexpr.h"
#include "features/decorate-uzdoom/uservars.h"
#include "features/net-snapshot/capture.h"
#include "features/net-snapshot/ghostactor.h"	// [Kaori-Chani] a mirror's user-variable writes
#include "features/net-session/netrole.h"

#include "actor.h"
#include "c_console.h"
#include "doomtype.h"
#include "info.h"
#include "p_lnspec.h"
#include "sc_man.h"
#include "tarray.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "v_text.h"

#include <cstring>

extern AActor *g_pSnapActionSelf;

namespace zx { namespace decorateblocks {

class FxBlockCall;
class ReturnStatement;
class FxBlockAssign;

// [Doruk-Aksoy] The block being parsed: its class, the calls it makes and its returns.
struct BlockParse
{
	PClass *cls;
	TArray<FxBlockCall *> calls;
	TArray<ReturnStatement *> returns;
	int loops = 0;	// [Doruk-Aksoy] how many loops the statement being parsed sits in
	int gated = 0;	// [Kaori-Chani] the line specials it gates, which a mirror refuses
	unsigned firstParam = StateParams.Size();	// [Doruk-Aksoy] where the parameters of the calls it makes start
	// [Kaori-Chani] The assignment the parse made last, and the block's flag that one of them
	// writes a user variable, set as it resolves and owned by the block.
	FxBlockAssign *lastAssign = nullptr;
	bool *assignsUser = nullptr;
};
static BlockParse *g_parse = nullptr;

// [Doruk-Aksoy] A loop body's parse, counted in the block's loop depth while it lasts.
struct LoopBodyParse
{
	LoopBodyParse() { ++g_parse->loops; }
	~LoopBodyParse() { --g_parse->loops; }
};

// [Doruk-Aksoy] One run of a block: whose frame it is, what its calls captured, and what it gave back.
struct BlockRun
{
	AActor *self;
	AActor *stateowner;
	FState *calling;
	StateCallData *statecall;
	int budget;
	bool inCall;
	bool capturing;	// [Doruk-Aksoy] the running call gives its jump back rather than taking it (ComputeCallReturnsState)
	actionf_p callFunc;
	FState *captured;
	unsigned int capturedFlags;
	int lastResult;
	bool hasValue;
	ExpVal value;
};
static BlockRun *g_run = nullptr;

bool InBlock()
{
	return g_parse != nullptr;
}


// [Doruk-Aksoy] A statement of a block, resolved with its class's expressions and run on each entry of its frame.
class BlockStatement
{
public:
	virtual ~BlockStatement() {}
	virtual bool Resolve(FCompileContext &ctx) = 0;
	virtual BlockSignal Exec(BlockRun &run) = 0;
	// [Doruk-Aksoy] Whether it ends in a return as UZDoom's ParseActions reads it: a return, or an if and else that both do.
	virtual bool EndsWithReturn() const { return false; }
	// [Doruk-Aksoy] How many calls of func among the block's every run of it makes, none for an if or a loop, whose conditions choose.
	virtual int CallsAlways(const TArray<FxBlockCall *> &, actionf_p) const { return 0; }
};

// [Doruk-Aksoy] Whether an expression is itself one of the block's calls, of func, and so always made.
static bool IsCallOf(const FxExpression *expr, const TArray<FxBlockCall *> &calls, actionf_p func);

// [Doruk-Aksoy] Resolves one expression of a statement in place, a condition as a truth value.
static bool ResolveIn(FxExpression *&x, FCompileContext &ctx, bool condition = false)
{
	if (x == nullptr)
		return true;
	x = condition ? x->ResolveAsBoolean(ctx) : x->Resolve(ctx);
	return x != nullptr;
}

// [Doruk-Aksoy] A condition's truth, a state being true when it is one.
static bool Truth(FxExpression *x, BlockRun &run)
{
	const ExpVal v = x->EvalExpression(run.self);
	return v.Type == VAL_State ? v.pointer != nullptr : v.GetBool();
}

class SequenceStatement : public BlockStatement
{
public:
	TDeletingArray<BlockStatement *> items;

	bool Resolve(FCompileContext &ctx)
	{
		bool ok = true;
		for (unsigned i = 0; i < items.Size(); i++)
			ok = items[i]->Resolve(ctx) && ok;
		return ok;
	}
	BlockSignal Exec(BlockRun &run)
	{
		for (unsigned i = 0; i < items.Size(); i++)
		{
			const BlockSignal s = items[i]->Exec(run);
			if (s != kBlockNext)
				return s;
		}
		return kBlockNext;
	}
	bool EndsWithReturn() const { return items.Size() > 0 && items[items.Size() - 1]->EndsWithReturn(); }
	int CallsAlways(const TArray<FxBlockCall *> &calls, actionf_p func) const
	{
		int n = 0;
		for (unsigned i = 0; i < items.Size(); i++)
		{
			n += items[i]->CallsAlways(calls, func);
			if (items[i]->EndsWithReturn())
				break;
		}
		return n;
	}
};

class ExpressionStatement : public BlockStatement
{
	FxExpression *expr;
public:
	explicit ExpressionStatement(FxExpression *x) : expr(x) {}
	~ExpressionStatement() { SAFE_DELETE(expr); }
	bool Resolve(FCompileContext &ctx) { return ResolveIn(expr, ctx); }
	BlockSignal Exec(BlockRun &run)
	{
		expr->EvalExpression(run.self);
		return kBlockNext;
	}
	int CallsAlways(const TArray<FxBlockCall *> &calls, actionf_p func) const { return IsCallOf(expr, calls, func); }
};

class IfStatement : public BlockStatement
{
	FxExpression *cond;
	BlockStatement *yes, *no;
	bool dropped;	// [Doruk-Aksoy] both sides empty, so its condition never runs (ComputeIfDropped)
public:
	IfStatement(FxExpression *c, BlockStatement *y, BlockStatement *n, bool d) : cond(c), yes(y), no(n), dropped(d) {}
	~IfStatement() { SAFE_DELETE(cond); delete yes; delete no; }
	bool Resolve(FCompileContext &ctx)
	{
		const bool ok = ResolveIn(cond, ctx, true);
		return yes->Resolve(ctx) && (no == nullptr || no->Resolve(ctx)) && ok;
	}
	BlockSignal Exec(BlockRun &run)
	{
		if (dropped)
			return kBlockNext;
		if (Truth(cond, run))
			return yes->Exec(run);
		return no != nullptr ? no->Exec(run) : kBlockNext;
	}
	bool EndsWithReturn() const { return no != nullptr && yes->EndsWithReturn() && no->EndsWithReturn(); }
};

// [Doruk-Aksoy] while, do-while and for, which differ only in where the test sits and what runs before and after each round.
class LoopStatement : public BlockStatement
{
	FxExpression *init, *cond, *iter;
	BlockStatement *body;
	bool testFirst;
public:
	LoopStatement(FxExpression *i, FxExpression *c, FxExpression *it, BlockStatement *b, bool first)
		: init(i), cond(c), iter(it), body(b), testFirst(first) {}
	~LoopStatement() { SAFE_DELETE(init); SAFE_DELETE(cond); SAFE_DELETE(iter); delete body; }
	bool Resolve(FCompileContext &ctx)
	{
		const bool ok = ResolveIn(init, ctx) && ResolveIn(cond, ctx, true) && ResolveIn(iter, ctx);
		return body->Resolve(ctx) && ok;
	}
	BlockSignal Exec(BlockRun &run)
	{
		if (init != nullptr)
			init->EvalExpression(run.self);
		for (bool first = true;; first = false)
		{
			if ((!first || testFirst) && cond != nullptr && !Truth(cond, run))
				return kBlockNext;
			if (!ComputeLoopBudgetSpend(run.budget))
				return kBlockStop;
			const LoopStep step = ComputeLoopStep(body->Exec(run));
			if (step.leave)
				return step.pass;
			if (iter != nullptr)
				iter->EvalExpression(run.self);
		}
	}
};

class JumpStatement : public BlockStatement
{
	BlockSignal signal;
public:
	explicit JumpStatement(BlockSignal s) : signal(s) {}
	bool Resolve(FCompileContext &) { return true; }
	BlockSignal Exec(BlockRun &) { return signal; }
};

class ReturnStatement : public BlockStatement
{
	FxExpression *expr;
public:
	explicit ReturnStatement(FxExpression *x) : expr(x) {}
	~ReturnStatement() { SAFE_DELETE(expr); }
	bool Resolve(FCompileContext &ctx) { return ResolveIn(expr, ctx); }
	BlockSignal Exec(BlockRun &run)
	{
		if (expr != nullptr)
		{
			// [Doruk-Aksoy] A state label is the frame owner's, a weapon's for a weapon, as ACTION_PARAM_STATE reads it.
			run.value = expr->EvalExpression(expr->ValueType == VAL_State ? run.stateowner : run.self);
			run.hasValue = true;
		}
		return kBlockReturn;
	}
	bool EndsWithReturn() const { return true; }
	// [Kaori-Chani] Whether it returns a state none of the block's calls gave, refused on a client.
	bool ReturnsLabel(const TArray<FxBlockCall *> &calls) const;
	int CallsAlways(const TArray<FxBlockCall *> &calls, actionf_p func) const { return IsCallOf(expr, calls, func); }
	// [Doruk-Aksoy] What it gives back, once resolved: nothing, a state, or a value.
	BlockReturn Kind() const { return expr == nullptr ? kReturnNothing : expr->ValueType == VAL_State ? kReturnState : kReturnValue; }
};


// [Kaori-Chani] Whether a call runs on the block's actor: any on an actor, but on a snapshot mirror
// only one a mirror runs (MirrorRunsCall), so A_GiveInventory and its kin act on the server alone.
static bool CallRunsOn(const BlockRun &run, actionf_p func, int paramIndex)
{
	if ((run.self == nullptr) || ((run.self->NetworkFlags & NETFL_MIRROR) == 0))
		return true;
	if (run.calling == nullptr)
		return false;
	FState call = *run.calling;
	call.ActionFunc = func;
	call.ParameterIndex = paramIndex + 1;
	if (zx::netsnapshot::MirrorRunsCall(&call))
		return true;
	// [Kaori-Chani] And a user-variable setter where props carry the words, its draws marked first.
	if (zx::netsnapshot::MirrorRunsSetter(run.self, &call) == false)
		return false;
	zx::netsnapshot::MarkMirrorUserWrite();
	return true;
}

// [Doruk-Aksoy] An action function called in a block, its parameters in StateParams as a frame's are.
class FxBlockCall : public FxExpression
{
public:
	actionf_p func;
	int paramIndex;
	bool returnsState;

	FxBlockCall(actionf_p f, int index, bool state, const FScriptPosition &pos)
		: FxExpression(pos), func(f), paramIndex(index), returnsState(state)
	{
		ValueType = returnsState ? VAL_State : VAL_Int;
		isresolved = true;
	}
	ExpVal EvalExpression(AActor *)
	{
		ExpVal ret;
		ret.Type = returnsState ? VAL_State : VAL_Int;
		ret.pointer = nullptr;
		BlockRun *const run = g_run;
		if (run == nullptr)
			return ret;
		const bool wasInCall = run->inCall, wasCapturing = run->capturing;
		const actionf_p wasFunc = run->callFunc;
		run->inCall = true;
		run->capturing = returnsState;
		run->callFunc = func;
		run->captured = nullptr;
		run->lastResult = true;
		AActor *const prevSelf = g_pSnapActionSelf;
		g_pSnapActionSelf = run->self;
		if (CallRunsOn(*run, func, paramIndex))
			func(run->self, run->stateowner, run->calling, paramIndex, run->statecall);
		g_pSnapActionSelf = prevSelf;
		run->inCall = wasInCall;
		run->capturing = wasCapturing;
		run->callFunc = wasFunc;
		if (returnsState)
			ret.pointer = run->captured;
		else
			ret.Int = run->lastResult;
		return ret;
	}
};

static bool IsCallOf(const FxExpression *expr, const TArray<FxBlockCall *> &calls, actionf_p func)
{
	for (unsigned i = 0; i < calls.Size(); i++)
		if (static_cast<const FxExpression *>(calls[i]) == expr)
			return calls[i]->func == func;
	return false;
}

bool ReturnStatement::ReturnsLabel(const TArray<FxBlockCall *> &calls) const
{
	if ((expr == nullptr) || (expr->ValueType != VAL_State))
		return false;
	for (unsigned i = 0; i < calls.Size(); i++)
		if (static_cast<FxExpression *>(calls[i]) == expr)
			return false;
	return true;
}

// [Doruk-Aksoy] A line special called in a block, which a client runs only for a client-side actor, as A_CallSpecial.
class FxBlockSpecialGate : public FxExpression
{
	FxExpression *call;
public:
	explicit FxBlockSpecialGate(FxExpression *c) : FxExpression(c->ScriptPosition), call(c) {}
	~FxBlockSpecialGate() { SAFE_DELETE(call); }
	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		SAFE_RESOLVE(call, ctx);
		ValueType = call->ValueType;
		return this;
	}
	ExpVal EvalExpression(AActor *self)
	{
		if (!ComputeBlockTakesJump(zx::net::InClientMode(), (self->NetworkFlags & NETFL_CLIENTSIDEONLY) != 0, false))
		{
			ExpVal none;
			none.Type = VAL_Int;
			none.Int = 0;
			return none;
		}
		return call->EvalExpression(self);
	}
};

class FxBlockAssign;

// [Kaori-Chani] An assignment statement run again on a mirror, over the words a later set told.
static void RerunAssign(AActor *self, const void *what, int index);

// [Doruk-Aksoy] The value an assignment's target holds before it is written, read by a compound assignment's operation.
class FxAssignCurrent : public FxExpression
{
public:
	FxBlockAssign *owner;
	explicit FxAssignCurrent(FxBlockAssign *o, const FScriptPosition &pos) : FxExpression(pos), owner(o) {}
	FxExpression *Resolve(FCompileContext &ctx);
	ExpVal EvalExpression(AActor *self);
};

// [Doruk-Aksoy] An assignment, a compound one or ++/-- on a user variable, an element of a user array, a native field a setter writes, or a native member.
class FxBlockAssign : public FxExpression
{
	FxExpression *target;
	FxExpression *value;
	FxExpression *index;
	FName name;
	bool isArray;
	bool givesOld;
	NativeField field;
	// [Doruk-Aksoy] A native member written as it is, and the command a server sends its change with.
	const PSymbolVariable *memberVar;
	FieldSend send;
	// [Doruk-Aksoy] The target's object, self or invoker, owned by the target.
	FxExpression *object;
public:
	double current;
	// [Kaori-Chani] Whether this statement can run again alone on a mirror, and its block's flag
	// that it writes a user variable, both set at the parse.
	bool rerunnable = false;
	bool *userFlag = nullptr;

	FxBlockAssign(FxExpression *t, FxExpression *v, bool old, const FScriptPosition &pos)
		: FxExpression(pos), target(t), value(v), index(nullptr), name(NAME_None), isArray(false), givesOld(old), field(kNativeFieldNone), memberVar(nullptr), send(kSendNone), object(nullptr), current(0) {}
	~FxBlockAssign() { SAFE_DELETE(target); SAFE_DELETE(value); }
	void SetValue(FxExpression *v) { value = v; }

	// [Doruk-Aksoy] A native field's write through its setter, giving the field as it reads after, or before for a postfix ++/--.
	ExpVal AssignField(AActor *self, AActor *obj)
	{
		current = target->EvalExpression(self).GetFloat();
		const double old = current;
		const ExpVal v = value->EvalExpression(self);
		WriteNativeField(obj, field, v.Type == VAL_Float ? v.Float : v.GetInt());
		ExpVal ret;
		ret.Type = VAL_Float;
		ret.Float = givesOld ? old : target->EvalExpression(self).GetFloat();
		return ret;
	}

	// [Doruk-Aksoy] Prints a run's fault at the block's line and gives the zero of the target's type, the write skipped.
	ExpVal Fault(AActor *obj, const FString &what)
	{
		Printf("%s\n", zx::decorateuzdoom::ComputeRuntimeFaultText(what.GetChars(), obj->GetClass()->TypeName.GetChars(), ScriptPosition.FileName.GetChars(), ScriptPosition.ScriptLine).c_str());
		ExpVal ret;
		ret.Type = static_cast<ExpValType>(ValueType.Type);
		ret.Int = 0;
		if (ret.Type == VAL_Float)
			ret.Float = 0;
		return ret;
	}

	// [Doruk-Aksoy] A native member's write as UZDoom stores it, typed as the member and giving it as it reads after, or before for a postfix ++/--.
	ExpVal AssignMember(AActor *self, AActor *obj)
	{
		const int at = index != nullptr ? index->EvalExpression(self).GetInt() : 0;
		if (!MemberIndexInBounds(memberVar, at))
		{
			FString what;
			what.Format("%d is out of bounds in array %s", at, name.GetChars());
			return Fault(obj, what);
		}
		current = ReadMember(obj, memberVar, at);
		const double old = current;
		const ExpVal v = value->EvalExpression(self);
		WriteMember(obj, memberVar, at, v.Type == VAL_Float ? v.Float : v.GetInt(), send);
		const double result = givesOld ? old : ReadMember(obj, memberVar, at);
		ExpVal ret;
		ret.Type = static_cast<ExpValType>(ValueType.Type);
		if (ret.Type == VAL_Float)
			ret.Float = result;
		else
			ret.Int = int(result);
		return ret;
	}

	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		SAFE_RESOLVE(target, ctx);
		FxClassMember *member = target->AsClassMember();
		if (FxArrayElement *element = target->AsArrayElement())
		{
			member = element->Array->AsClassMember();
			index = element->index;
			isArray = true;
		}
		if (member == nullptr)
		{
			ScriptPosition.Message(MSG_ERROR, "Only a user variable can be assigned in a { } block");
			delete this;
			return nullptr;
		}
		if (!member->membervar->bUserVar)
		{
			const char *fieldName = member->membervar->SymbolName.GetChars();
			field = isArray ? kNativeFieldNone : ComputeNativeField(fieldName);
			if (field == kNativeFieldNone)
			{
				// [Doruk-Aksoy] UZDoom writes its writable members as they are; a read-only one is refused.
				const FieldWrite write = ComputeFieldWrite(fieldName);
				const char *hint = ComputeFieldWriteHint(fieldName);
				if (write.access == kFieldReadOnly && hint != nullptr)
					ScriptPosition.Message(MSG_ERROR, "'%s' is read-only; use %s", fieldName, hint);
				else if (write.access == kFieldReadOnly)
					ScriptPosition.Message(MSG_ERROR, "'%s' is read-only", fieldName);
				else if (write.access == kFieldNotAssignable)
					ScriptPosition.Message(MSG_ERROR, "'%s' cannot be assigned in a { } block", fieldName);
				if (write.access != kFieldWritable)
				{
					delete this;
					return nullptr;
				}
				memberVar = member->membervar;
				send = write.send;
			}
		}
		// [Kaori-Chani] A user variable's, which makes its block a setter a mirror runs.
		if ((field == kNativeFieldNone) && (memberVar == nullptr) && (userFlag != nullptr))
			*userFlag = true;
		name = member->membervar->SymbolName;
		object = member->classx;
		ValueType = target->ValueType.Type == VAL_Float ? VAL_Float : VAL_Int;
		SAFE_RESOLVE(value, ctx);
		return this;
	}

	ExpVal EvalExpression(AActor *self)
	{
		using namespace zx::decorateuzdoom;
		AActor *const obj = object->EvalExpression(self).GetPointer<AActor>();
		ExpVal ret;
		ret.Type = static_cast<ExpValType>(ValueType.Type);
		ret.Int = 0;
		if (obj == nullptr)
		{
			if (ret.Type == VAL_Float)
				ret.Float = 0;
			return ret;
		}
		// [Kaori-Chani] A mirror at rest wakes before it is written.
		obj->WakeResting();
		if (field != kNativeFieldNone)
			return AssignField(self, obj);
		if (memberVar != nullptr)
			return AssignMember(self, obj);
		const int at = index != nullptr ? index->EvalExpression(self).GetInt() : 0;
		const UserVarSlot slot = FindUserVar(obj, name, isArray ? kUserVarArray : kUserVarScalar, at);
		if (slot.miss != kUserVarFound)
		{
			FString what;
			if (slot.miss == kUserVarOutOfBounds)
				what.Format("%d is out of bounds in array %s", at, name.GetChars());
			else
				what.Format("%s is not a user %s", name.GetChars(), isArray ? "array" : "variable");
			return Fault(obj, what);
		}
		current = LoadUserVar(slot);
		const double old = current;
		// [Kaori-Chani] A mirror's draws marked first, as a value that drew can't come out again.
		if ((obj->NetworkFlags & NETFL_MIRROR) != 0)
			zx::netsnapshot::MarkMirrorUserWrite();
		const ExpVal v = value->EvalExpression(self);
		// [Kaori-Chani] A mirror's write at or before its told words' tic is theirs already.
		if (zx::netsnapshot::MirrorWritesUserVar(obj))
		{
			if (v.Type == VAL_Float)
				StoreUserVar(slot, v.Float);
			else
				StoreUserVar(slot, v.GetInt());
			// [Kaori-Chani] Logged to go again over a later told set: this statement alone where it
			// runs so, on its own actor, else its value.
			zx::netsnapshot::NoteMirrorUserWrite(obj, slot.address, slot.isFloat ? 8u : 4u,
				(rerunnable && (obj == self)) ? RerunAssign : nullptr, this, 0);
		}
		const double result = givesOld ? old : LoadUserVar(slot);
		if (ret.Type == VAL_Float)
			ret.Float = result;
		else
			ret.Int = int(result);
		return ret;
	}
};

static void RerunAssign(AActor *self, const void *what, int)
{
	const_cast<FxBlockAssign *>(static_cast<const FxBlockAssign *>(what))->EvalExpression(self);
}

// [Doruk-Aksoy] Typed as the target, resolved by then, so an int variable's /=, %= and shifts stay integer operations.
FxExpression *FxAssignCurrent::Resolve(FCompileContext &)
{
	CHECKRESOLVED();
	ValueType = owner->ValueType;
	return this;
}

ExpVal FxAssignCurrent::EvalExpression(AActor *)
{
	ExpVal ret;
	ret.Type = static_cast<ExpValType>(owner->ValueType.Type);
	if (ret.Type == VAL_Float)
		ret.Float = owner->current;
	else
		ret.Int = int(owner->current);
	return ret;
}

// [Doruk-Aksoy] The root of a block, kept in StateParams so it is resolved with its class's expressions and freed with them.
class FxBlock : public FxExpression
{
public:
	SequenceStatement *body;
	TArray<FxBlockCall *> calls;
	TArray<ReturnStatement *> returns;
	int gated = 0;	// [Kaori-Chani] as BlockParse counts them
	unsigned firstParam = 0;	// [Doruk-Aksoy] as BlockParse holds it
	bool *assignsUser = nullptr;	// [Kaori-Chani] as BlockParse holds it, owned here
	bool warned;

	FxBlock(SequenceStatement *b, const FScriptPosition &pos) : FxExpression(pos), body(b), warned(false)
	{
		ValueType = VAL_Int;
	}
	~FxBlock() { delete body; delete assignsUser; }
	FxExpression *Resolve(FCompileContext &ctx)
	{
		CHECKRESOLVED();
		// [Doruk-Aksoy] A block resolves after the parse's error count is checked, so an error inside it fails the block itself.
		const int errorsBefore = FScriptPosition::ErrorCounter;
		const bool statementsResolved = body->Resolve(ctx);
		if (!ComputeBlockResolved(statementsResolved, errorsBefore, FScriptPosition::ErrorCounter))
		{
			delete this;
			return nullptr;
		}
		// [Doruk-Aksoy] UZDoom ends a block that does not end in a return with a bare one, which every other return must then match.
		TArray<BlockReturn> kinds;
		for (unsigned i = 0; i < returns.Size(); i++)
			kinds.Push(returns[i]->Kind());
		if (!body->EndsWithReturn())
			kinds.Push(kReturnNothing);
		if (!ComputeReturnsAgree(kinds.Size() > 0 ? &kinds[0] : nullptr, kinds.Size()))
		{
			ScriptPosition.Message(MSG_ERROR, "Return type mismatch");
			delete this;
			return nullptr;
		}
		return this;
	}
};


static SequenceStatement *ParseSequence(FScanner &sc);

// [Doruk-Aksoy] One expression, left for the class's expressions to resolve.
static FxExpression *ParseOpenExpression(FScanner &sc)
{
	return ParseExpressionUnresolved(sc, g_parse->cls);
}

// [Doruk-Aksoy] A '{' that must come next, then the statements through its '}'.
static SequenceStatement *ParseBraced(FScanner &sc)
{
	sc.MustGetStringName("{");
	return ParseSequence(sc);
}

static BlockStatement *ParseIf(FScanner &sc)
{
	sc.MustGetStringName("(");
	FxExpression *cond = ParseOpenExpression(sc);
	sc.MustGetStringName(")");
	const FScriptPosition pos(sc);
	SequenceStatement *yes = ParseBraced(sc);
	BlockStatement *no = nullptr;
	bool elseIsIf = false;
	unsigned elseStatements = 0;
	if (sc.CheckString("else"))
	{
		elseIsIf = sc.CheckString("if");
		if (elseIsIf)
			no = ParseIf(sc);
		else
		{
			SequenceStatement *braced = ParseBraced(sc);
			elseStatements = braced->items.Size();
			no = braced;
		}
	}
	const bool dropped = ComputeIfDropped(yes->items.Size(), no != nullptr, elseIsIf, elseStatements);
	if (dropped)
		pos.Message(MSG_WARNING, "empty if statement");
	return new IfStatement(cond, yes, no, dropped);
}

static BlockStatement *ParseWhile(FScanner &sc)
{
	sc.MustGetStringName("(");
	FxExpression *cond = ParseOpenExpression(sc);
	sc.MustGetStringName(")");
	LoopBodyParse inLoop;
	return new LoopStatement(nullptr, cond, nullptr, ParseBraced(sc), true);
}

// [Doruk-Aksoy] A do-while's body, parsed inside its loop.
static BlockStatement *ParseLoopBody(FScanner &sc)
{
	LoopBodyParse inLoop;
	return ParseBraced(sc);
}

static BlockStatement *ParseDoWhile(FScanner &sc)
{
	BlockStatement *body = ParseLoopBody(sc);
	sc.MustGetStringName("while");
	sc.MustGetStringName("(");
	FxExpression *cond = ParseOpenExpression(sc);
	sc.MustGetStringName(")");
	sc.MustGetStringName(";");
	return new LoopStatement(nullptr, cond, nullptr, body, false);
}

// [Doruk-Aksoy] An expression up to the given closing string, or nothing when the closer comes at once.
static FxExpression *ParseOptional(FScanner &sc, const char *closer)
{
	if (sc.CheckString(closer))
		return nullptr;
	FxExpression *x = ParseOpenExpression(sc);
	sc.MustGetStringName(closer);
	return x;
}

static BlockStatement *ParseFor(FScanner &sc)
{
	sc.MustGetStringName("(");
	FxExpression *init = ParseOptional(sc, ";");
	FxExpression *cond = ParseOptional(sc, ";");
	FxExpression *iter = ParseOptional(sc, ")");
	return new LoopStatement(init, cond, iter, ParseLoopBody(sc), true);
}

static BlockStatement *ParseStatement(FScanner &sc)
{
	if (sc.Compare("if"))
		return ParseIf(sc);
	if (sc.Compare("while"))
		return ParseWhile(sc);
	if (sc.Compare("do"))
		return ParseDoWhile(sc);
	if (sc.Compare("for"))
		return ParseFor(sc);
	if (sc.Compare("return"))
	{
		ReturnStatement *ret = new ReturnStatement(ParseOptional(sc, ";"));
		g_parse->returns.Push(ret);
		return ret;
	}
	if (sc.Compare("break") || sc.Compare("continue"))
	{
		const BlockSignal signal = sc.Compare("break") ? kBlockBreak : kBlockContinue;
		if (const char *outside = ComputeLoopJumpError(signal, g_parse->loops))
			sc.ScriptError("%s", outside);
		sc.MustGetStringName(";");
		return new JumpStatement(signal);
	}
	sc.UnGet();
	// [Kaori-Chani] A statement that is one assignment, in no loop and calling nothing, can run
	// again alone on a mirror, its value worked out over the words a later set tells.
	const unsigned int callsBefore = g_parse->calls.Size();
	g_parse->lastAssign = nullptr;
	FxExpression *x = ParseOpenExpression(sc);
	FxBlockAssign *const assign = g_parse->lastAssign;
	if ((assign != nullptr) && (static_cast<FxExpression *>(assign) == x))
		assign->rerunnable = (g_parse->loops == 0) && (g_parse->calls.Size() == callsBefore);
	sc.MustGetStringName(";");
	return new ExpressionStatement(x);
}

// [Doruk-Aksoy] Statements through the '}' that closes them, the '{' already read.
static SequenceStatement *ParseSequence(FScanner &sc)
{
	SequenceStatement *seq = new SequenceStatement;
	try
	{
		sc.MustGetString();
		while (!sc.Compare("}"))
		{
			seq->items.Push(ParseStatement(sc));
			sc.MustGetString();
		}
	}
	catch (...)
	{
		delete seq;
		throw;
	}
	return seq;
}

static void ZxRunBlock(AActor *self, AActor *stateowner, FState *CallingState, int ParameterIndex, StateCallData *statecall);
// [Doruk-Aksoy] Makes a parsed body the frame's action, kept with the class's expressions until they resolve.
static void SetBlockAction(SequenceStatement *body, const BlockParse &parse, const FScriptPosition &pos, PClass *cls, FState &state);

void ParseBlockState(FScanner &sc, PClass *cls, FState &state)
{
	BlockParse parse;
	parse.cls = cls;
	BlockParse *const outer = g_parse;
	g_parse = &parse;
	const FScriptPosition pos(sc);
	SequenceStatement *body = nullptr;
	try
	{
		body = ParseSequence(sc);
	}
	catch (...)
	{
		g_parse = outer;
		throw;
	}
	g_parse = outer;
	// [Doruk-Aksoy] uzdoom@8a6230d64a: an empty block is no action.
	if (body->items.Size() == 0)
	{
		delete body;
		return;
	}
	SetBlockAction(body, parse, pos, cls, state);
}

void ParseCallState(FScanner &sc, PClass *cls, FState &state, bool givesValue)
{
	BlockParse parse;
	parse.cls = cls;
	BlockParse *const outer = g_parse;
	g_parse = &parse;
	const FScriptPosition pos(sc);
	SequenceStatement *body = new SequenceStatement;
	try
	{
		FxExpression *call = ParseOpenExpression(sc);
		if (givesValue)
		{
			ReturnStatement *ret = new ReturnStatement(call);
			parse.returns.Push(ret);
			body->items.Push(ret);
		}
		else
		{
			body->items.Push(new ExpressionStatement(call));
		}
	}
	catch (...)
	{
		g_parse = outer;
		delete body;
		throw;
	}
	g_parse = outer;
	SetBlockAction(body, parse, pos, cls, state);
}

static void SetBlockAction(SequenceStatement *body, const BlockParse &parse, const FScriptPosition &pos, PClass *cls, FState &state)
{
	FxBlock *block = new FxBlock(body, pos);
	block->calls = parse.calls;
	block->returns = parse.returns;
	block->gated = parse.gated;
	block->firstParam = parse.firstParam;
	block->assignsUser = parse.assignsUser;
	const int index = StateParams.Reserve(1, cls);
	StateParams.Set(index, block);
	state.ActionFunc = ZxRunBlock;
	state.ParameterIndex = index + 1;
}

FxExpression *ParseActionCall(FScanner &sc, const PClass *cls, FName name)
{
	// [Doruk-Aksoy] uzdoom@62afe5f0a9: ACS_NamedExecuteWithResult stays the special that gives its script's result.
	if (g_parse == nullptr || cls == nullptr || name == NAME_ACS_NamedExecuteWithResult)
		return nullptr;
	PSymbol *sym = cls->Symbols.FindSymbol(name, true);
	if (sym == nullptr || sym->SymbolType != SYM_ActionFunction)
		return nullptr;
	PSymbolActionFunction *afd = static_cast<PSymbolActionFunction *>(sym);
	const FScriptPosition pos(sc);
	// [Doruk-Aksoy] No frame letters: UZDoom takes a block call's jump offset on a line of several frames, counted from its first.
	const int index = ParseActionParameters(sc, g_parse->cls, afd, FString(), zx::decorateuzdoom::ParsingStateIndex());
	const bool returnsState = ComputeCallReturnsState(name.GetChars(), strpbrk(afd->Arguments.GetChars(), "lL") != nullptr);
	FxBlockCall *call = new FxBlockCall(afd->Function, index - 1, returnsState, pos);
	g_parse->calls.Push(call);
	return call;
}

FxExpression *GateSpecialCall(FName name, FxExpression *call)
{
	if (g_parse == nullptr || call == nullptr)
		return call;
	if (name != NAME_ACS_NamedExecuteWithResult && P_FindLineSpecial(name.GetChars(), nullptr, nullptr) == 0)
		return call;
	++g_parse->gated;
	return new FxBlockSpecialGate(call);
}

bool IsAssignToken(int token)
{
	switch (token)
	{
	case '=': case TK_AddEq: case TK_SubEq: case TK_MulEq: case TK_DivEq: case TK_ModEq:
	case TK_LShiftEq: case TK_RShiftEq: case TK_URShiftEq: case TK_AndEq: case TK_OrEq: case TK_XorEq:
		return true;
	default:
		return false;
	}
}

// [Doruk-Aksoy] The operation a compound assignment applies to its target's value and the right side.
static FxExpression *CompoundOperation(int token, FxExpression *left, FxExpression *right)
{
	switch (token)
	{
	case TK_AddEq: return new FxAddSub('+', left, right);
	case TK_SubEq: return new FxAddSub('-', left, right);
	case TK_MulEq: return new FxMulDiv('*', left, right);
	case TK_DivEq: return new FxMulDiv('/', left, right);
	case TK_ModEq: return new FxMulDiv('%', left, right);
	case TK_LShiftEq: return new FxBinaryInt(TK_LShift, left, right);
	case TK_RShiftEq: return new FxBinaryInt(TK_RShift, left, right);
	case TK_URShiftEq: return new FxBinaryInt(TK_URShift, left, right);
	case TK_AndEq: return new FxBinaryInt('&', left, right);
	case TK_OrEq: return new FxBinaryInt('|', left, right);
	default: return new FxBinaryInt('^', left, right);
	}
}

// [Kaori-Chani] An assignment the block's parse keeps, its last and with the block's user flag.
static FxBlockAssign *NoteAssign(FxBlockAssign *assign)
{
	if (g_parse == nullptr)
		return assign;
	if (g_parse->assignsUser == nullptr)
		g_parse->assignsUser = new bool(false);
	assign->userFlag = g_parse->assignsUser;
	g_parse->lastAssign = assign;
	return assign;
}

FxExpression *MakeAssignment(FxExpression *target, int token, FxExpression *value, const FScriptPosition &pos)
{
	if (token == '=')
		return NoteAssign(new FxBlockAssign(target, value, false, pos));
	FxBlockAssign *assign = new FxBlockAssign(target, nullptr, false, pos);
	assign->SetValue(CompoundOperation(token, new FxAssignCurrent(assign, pos), value));
	return NoteAssign(assign);
}

FxExpression *MakeIncrDecr(FxExpression *target, int token, bool prefix, const FScriptPosition &pos)
{
	FxBlockAssign *assign = new FxBlockAssign(target, nullptr, !prefix, pos);
	assign->SetValue(new FxAddSub(token == TK_Incr ? '+' : '-', new FxAssignCurrent(assign, pos), new FxConstant(1, pos)));
	return NoteAssign(assign);
}


// [Doruk-Aksoy] The frame's name for a console message: its class and its place among the class's frames.
static FString FrameName(const FState *state)
{
	const PClass *owner = FState::StaticFindStateOwner(state);
	FString name;
	if (owner != nullptr && owner->ActorInfo != nullptr)
		name.Format("%s frame %d", owner->TypeName.GetChars(), int(state - owner->ActorInfo->OwnedStates));
	else
		name = "a frame";
	return name;
}

static void ZxRunBlock(AActor *self, AActor *stateowner, FState *CallingState, int ParameterIndex, StateCallData *statecall)
{
	FxBlock *block = static_cast<FxBlock *>(StateParams.Get(ParameterIndex));
	if (block == nullptr || self == nullptr)
		return;
	BlockRun run;
	run.self = self;
	run.stateowner = stateowner != nullptr ? stateowner : self;
	run.calling = CallingState;
	run.statecall = statecall;
	run.budget = kBlockLoopBudget;
	run.inCall = false;
	run.capturing = false;
	run.callFunc = nullptr;
	run.captured = nullptr;
	run.capturedFlags = 0;
	run.lastResult = true;
	run.hasValue = false;
	BlockRun *const outer = g_run;
	g_run = &run;
	// [Kaori-Chani] net-snapshot's draw over a block a mirror runs whole, so a roll in its
	// conditions draws by the hash in run order on both ends, closed before its jump is taken.
	zx::netsnapshot::JumpDrawScope draw(self, run.stateowner, CallingState);
	const BlockSignal signal = block->body->Exec(run);
	draw.Close();
	g_run = outer;

	if (signal == kBlockStop && !block->warned)
	{
		block->warned = true;
		Printf(TEXTCOLOR_RED "%s: a { } block looped more than %d times and was stopped\n", FrameName(CallingState).GetChars(), kBlockLoopBudget);
	}
	BlockReturn kind = kReturnNothing;
	if (signal == kBlockStop)
		kind = kReturnState;
	else if (run.hasValue)
		kind = run.value.Type == VAL_State ? kReturnState : kReturnValue;

	if (kind == kReturnState && signal != kBlockStop && run.value.pointer != nullptr)
	{
		FState *const target = static_cast<FState *>(run.value.pointer);
		const bool captured = target == run.captured;
		if (ComputeBlockTakesJump(zx::net::InClientMode(), (self->NetworkFlags & NETFL_CLIENTSIDEONLY) != 0, captured))
			ApplyJump(self, CallingState, target, statecall, captured ? run.capturedFlags : static_cast<unsigned int>(CLIENTUPDATE_FRAME));
	}
	if (statecall != nullptr)
		statecall->Result = ComputeChainResult(kind, kind == kReturnValue && run.value.GetBool());
	// [Doruk-Aksoy] Once, as the outermost block ends, so a loop's many writes of one member go as one command, after any jump the block took.
	if (outer == nullptr)
		SendMemberChanges();
}

bool CaptureJump(AActor *self, FState *calling, FState *jumpto, unsigned int clientUpdateFlags)
{
	BlockRun *const run = g_run;
	if (run == nullptr || !run->inCall || !run->capturing || run->self != self || run->calling != calling)
		return false;
	run->captured = jumpto;
	run->capturedFlags = clientUpdateFlags;
	return true;
}

void NoteResult(const AActor *self, int result)
{
	BlockRun *const run = g_run;
	if (run != nullptr && run->inCall && run->self == self)
		run->lastResult = result;
}

actionf_p RunningAction(const AActor *self, actionf_p fallback)
{
	BlockRun *const run = g_run;
	return (run != nullptr && run->inCall && run->self == self) ? run->callFunc : fallback;
}


bool IsBlockState(const FState *state)
{
	return state != nullptr && state->ActionFunc == ZxRunBlock;
}

int BlockCallCount(const FState *state)
{
	if (!IsBlockState(state))
		return 0;
	const FxBlock *block = static_cast<const FxBlock *>(StateParams.Get(state->ParameterIndex - 1));
	return block != nullptr ? int(block->calls.Size()) : 0;
}

FState BlockCallState(const FState *state, int i)
{
	FState call = *state;
	const FxBlock *block = static_cast<const FxBlock *>(StateParams.Get(state->ParameterIndex - 1));
	call.ActionFunc = block->calls[i]->func;
	call.ParameterIndex = block->calls[i]->paramIndex + 1;
	return call;
}

bool BlockMirrorRefuses(const FState *state)
{
	if (!IsBlockState(state))
		return false;
	const FxBlock *block = static_cast<const FxBlock *>(StateParams.Get(state->ParameterIndex - 1));
	if (block == nullptr)
		return false;
	if (block->gated > 0)
		return true;
	for (unsigned i = 0; i < block->returns.Size(); i++)
		if (block->returns[i]->ReturnsLabel(block->calls))
			return true;
	return false;
}

// [Kaori-Chani] Whether a block assigns a user variable, as its resolve found.
static bool BlockAssignsUserVar(const FState *state)
{
	if (!IsBlockState(state))
		return false;
	const FxBlock *block = static_cast<const FxBlock *>(StateParams.Get(state->ParameterIndex - 1));
	return (block != nullptr) && (block->assignsUser != nullptr) && *block->assignsUser;
}

// [Doruk-Aksoy] Whether a block evaluates a special, in its own entry or its calls' parameters before it, whichever class declares the call.
static bool BlockRunsSpecial(const FState *state)
{
	if (!IsBlockState(state))
		return false;
	const unsigned own = state->ParameterIndex - 1;
	const FxBlock *block = static_cast<const FxBlock *>(StateParams.Get(own));
	for (unsigned i = block != nullptr ? block->firstParam : own; i <= own; i++)
		if (StateParams.SpecialCallOwner(i) != nullptr)
			return true;
	return false;
}

// [Doruk-Aksoy] How many calls of func a block's every run makes.
static int BlockCallsAlways(const FState *state, actionf_p func)
{
	if (!IsBlockState(state))
		return 0;
	const FxBlock *block = static_cast<const FxBlock *>(StateParams.Get(state->ParameterIndex - 1));
	return block != nullptr ? block->body->CallsAlways(block->calls, func) : 0;
}

// [Doruk-Aksoy] The snapshot netcode reads a block's calls through this, as it sits below this feature.
// [Kaori-Chani] And whether a block does what a mirror refuses, for its synced A_Jump.
// [Kaori-Chani] And whether one assigns a user variable, as a setter a mirror runs.
static const bool g_bFrameCallsInstalled = (zx::netsnapshot::SetFrameCallReader({ BlockCallCount,
	BlockCallState, RunningAction, BlockMirrorRefuses, BlockAssignsUserVar, BlockRunsSpecial, BlockCallsAlways }), true);

}} // namespace zx::decorateblocks
