// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATE_METHODS_H
#define ZX_DECORATE_METHODS_H

#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] Whether name is one of UZDoom's Actor methods this feature lets DECORATE call.
bool IsMethodName(FName name);

// [Doruk-Aksoy] Whether that method gives nothing back, so a frame that calls it reports nothing to a CustomInventory chain.
bool IsVoidMethod(FName name);

// [Doruk-Aksoy] Whether a method's argument at index is read as a word, as UZDoom's ParseParameter reads a name, string, sound, colour or class.
bool ArgumentIsWord(FName name, unsigned index);

// [Doruk-Aksoy] Whether a method's argument at index is a state label, quoted or a frame offset.
bool ArgumentIsStateLabel(FName name, unsigned index);

// [Doruk-Aksoy] A call to one of the methods, or NULL when name is none of them.
FxExpression *CreateMethodCall(FName name, FArgumentList *args, const FScriptPosition &pos);

// [Doruk-Aksoy] Once every class is defined: a warning for each class an argument named that none is, an error for each of the wrong kind, the errors counted.
int CheckLateClasses();

}} // namespace zx::decoratemethods

#endif // ZX_DECORATE_METHODS_H
