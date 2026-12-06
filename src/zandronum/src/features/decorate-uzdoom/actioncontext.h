// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTIONCONTEXT_H
#define ZX_ACTIONCONTEXT_H

#include "features/decorate-uzdoom/computation/actioncontext_compute.h"

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The action running now, which DECORATE's invoker and stateinfo read (implicitpointers.cpp).
extern ActionContext g_actionContext;

// [Doruk-Aksoy] Holds an action's context while it runs and gives back the one before, even when the action throws.
class ActionContextScope
{
	ActionContext saved;
public:
	ActionContextScope(const void *self, const void *invoker, const void *state, bool psprite, bool chain, int pspIndex)
		: saved(g_actionContext)
	{
		const ActionContext running = { self, invoker, state, ComputeStateCallType(psprite, chain), psprite ? pspIndex : 0 };
		g_actionContext = running;
	}
	~ActionContextScope() { g_actionContext = saved; }
	ActionContextScope(const ActionContextScope &) = delete;
	ActionContextScope &operator=(const ActionContextScope &) = delete;
};

}} // namespace zx::decorateuzdoom

#endif // ZX_ACTIONCONTEXT_H
