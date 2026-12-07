// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTIONCONTEXT_COMPUTE_H
#define ZX_ACTIONCONTEXT_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] A pointer DECORATE names without declaring it, as UZDoom's action functions take self, invoker and stateinfo.
enum ImplicitPointer
{
	kImplicitNone,
	kImplicitSelf,
	kImplicitInvoker,
	kImplicitStateInfo,
};

// [Doruk-Aksoy] What reached a state's action, numbered as UZDoom's EStateType.
enum StateCallType
{
	kStateCallActor = 0,
	kStateCallPsprite = 1,
	kStateCallChain = 2,
};

// [Doruk-Aksoy] A field of stateinfo DECORATE can read, as ZScript's FStateParamInfo names it.
enum StateInfoField
{
	kStateInfoNone,
	kStateInfoStateType,
	kStateInfoPSPIndex,
};

// [Doruk-Aksoy] The action running now: the actor it runs on, the actor whose state it is, that state, how it was reached and its weapon layer.
struct ActionContext
{
	const void *self;
	const void *invoker;
	const void *state;
	int stateType;
	int pspIndex;
};

// [Doruk-Aksoy] Which implicit pointer an identifier names, case ignored, so invoker and stateinfo (self is a keyword token).
ImplicitPointer ComputeImplicitPointer(const char *identifier);

// [Doruk-Aksoy] Which stateinfo field a member name is, case ignored, kStateInfoNone for any other.
StateInfoField ComputeStateInfoField(const char *member);

// [Doruk-Aksoy] How an action was reached: a CustomInventory chain, a weapon layer, or an actor's own state.
StateCallType ComputeStateCallType(bool psprite, bool chain);

// [Doruk-Aksoy] The context an expression for self reads: the running action's when it runs on self, else self as its own invoker with no state.
ActionContext ComputeContextFor(const ActionContext &current, const void *self);

}} // namespace zx::decorateuzdoom

#endif // ZX_ACTIONCONTEXT_COMPUTE_H
