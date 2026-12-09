// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/scriptcvar_compute.h"

namespace zx { namespace zscript {

ScriptCVarKind ComputeScriptCVarKind(ECVarType type, bool isFlag, bool isMask)
{
	switch (type)
	{
	case CVAR_Bool: return ScriptCVarKind::Bool;
	case CVAR_Int: return ScriptCVarKind::Int;
	case CVAR_Color: return ScriptCVarKind::Color;
	case CVAR_Float: return ScriptCVarKind::Float;
	case CVAR_String: return ScriptCVarKind::String;
	case CVAR_Dummy:
		if (isFlag) return ScriptCVarKind::Flag;
		if (isMask) return ScriptCVarKind::Mask;
		return ScriptCVarKind::Unreadable;
	default: return ScriptCVarKind::Unreadable;
	}
}

int ComputeFlagBitNum(unsigned int bitval)
{
	int num = 0;
	while (bitval > 1)
	{
		bitval >>= 1;
		num++;
	}
	return num;
}

}} // namespace zx::zscript
