// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_IMPLICITPOINTERS_H
#define ZX_IMPLICITPOINTERS_H

#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "features/decorate-uzdoom/actioncontext.h"

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] self, invoker or stateinfo as a pointer DECORATE reads, compares and tests, as UZDoom's action functions take them.
class FxImplicitPointer : public FxExpression
{
public:
	ImplicitPointer which;

	FxImplicitPointer(ImplicitPointer w, const FScriptPosition &pos) : FxExpression(pos), which(w) {}
	FxImplicitPointer *AsImplicitPointer() { return this; }
	FxExpression *Resolve(FCompileContext &ctx);
	ExpVal EvalExpression(AActor *self);
};

// [Doruk-Aksoy] The implicit pointer an identifier names, or NULL for any other name.
FxExpression *CreateImplicitPointer(FName identifier, const FScriptPosition &pos);

// [Doruk-Aksoy] self as a pointer, the keyword DECORATE's scanner gives its own token.
FxExpression *CreateSelfPointer(const FScriptPosition &pos);

// [Doruk-Aksoy] base.member, ours where UZDoom's DECORATE has no '.': a variable of self or invoker, or a field of stateinfo.
FxExpression *CreateImplicitMember(FxExpression *base, FName member, const FScriptPosition &pos);

}} // namespace zx::decorateuzdoom

#endif // ZX_IMPLICITPOINTERS_H
