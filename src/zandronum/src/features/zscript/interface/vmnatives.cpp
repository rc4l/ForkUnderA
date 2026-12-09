// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/scripting/interface/vmnatives.cpp, the natives FUA binds so far; the rest follows as later phases bind them.
/*
** vmnatives.cpp
**
** VM exports for engine backend classes
**
**---------------------------------------------------------------------------
**
** Copyright 2005-2020 Christoph Oelckers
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

#include "features/zscript/compat/engine.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/compat/printf.h"
#include "features/zscript/core/types.h"

namespace zs {

DEFINE_ACTION_FUNCTION(_Console, Printf)
{
	PARAM_PROLOGUE;
	PARAM_VA_POINTER(va_reginfo)	// Get the hidden type information array

	FString s = FStringFormat(VM_ARGS_NAMES);
	Printf("%s\n", s.GetChars());
	return 0;
}

DEFINE_ACTION_FUNCTION(_Console, PrintfEx)
{
	PARAM_PROLOGUE;
	PARAM_INT(printlevel);
	PARAM_VA_POINTER(va_reginfo)	// Get the hidden type information array

	FString s = FStringFormat(VM_ARGS_NAMES,1);

	Printf(static_cast<PrintFlag>(printlevel),"%s\n", s.GetChars());
	return 0;
}

DEFINE_ACTION_FUNCTION(_Console, DebugPrintf)
{
	PARAM_PROLOGUE;
	PARAM_INT(debugLevel);
	PARAM_VA_POINTER(va_reginfo);

	FString s = FStringFormat(VM_ARGS_NAMES, 1);
	DPrintf(debugLevel, "%s\n", s.GetChars());
	return 0;
}

PFunction * FindFunctionPointer(PClass * cls, int fn_name)
{
	auto fn = dyn_cast<PFunction>(cls->FindSymbol(ENamedName(fn_name), true));
	return (fn && (fn->Variants[0].Flags & (VARF_Action | VARF_Virtual)) == 0 ) ? fn : nullptr;
}

DEFINE_ACTION_FUNCTION_NATIVE(DObject, FindFunction, FindFunctionPointer)
{
	PARAM_PROLOGUE;
	PARAM_CLASS(cls, DObject);
	PARAM_NAME(fn);

	ACTION_RETURN_POINTER(FindFunctionPointer(cls, fn.GetIndex()));
}

static int ValidateNameIndex(int index)
{
	return FName(ENamedName(index)).IsValidName() ? index : 0;
}

DEFINE_ACTION_FUNCTION_NATIVE(DObject, ValidateNameIndex, ValidateNameIndex)
{
	PARAM_PROLOGUE;
	PARAM_INT(index);

	ACTION_RETURN_INT(ValidateNameIndex(index));
}

} // namespace zs
