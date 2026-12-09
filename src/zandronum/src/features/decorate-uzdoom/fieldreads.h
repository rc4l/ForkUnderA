// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEUZDOOM_FIELDREADS_H
#define ZX_DECORATEUZDOOM_FIELDREADS_H

#include "name.h"

class FxExpression;
struct PClass;
struct FScriptPosition;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] A read of what UZDoom's DECORATE names as an Actor field, a b<FLAG> or a global that ours keeps elsewhere, or NULL when the name is none of them.
FxExpression *CreateFieldRead(FName name, const PClass *cls, const FScriptPosition &pos);

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEUZDOOM_FIELDREADS_H
