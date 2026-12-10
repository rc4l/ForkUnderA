// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] UZDoom's CVar natives under NetsafeZScript: a script finds no password or private server setting, reads the engine's public and listed cvars, and changes only its own mod's.

#include "c_cvars.h"
#include "d_player.h"
#include "doomstat.h"
#include "v_text.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/vm/vm.h"
#include "features/zscript/computation/scriptcvar_compute.h"

namespace zs {

namespace {

using zx::zscript::ComputeScriptCVarAccess;
using zx::zscript::ScriptCVarAccess;

// [rc4l] The cvar if a script may see it, else null as though there were none.
FBaseCVar *Visible(FBaseCVar *cvar)
{
	return cvar != nullptr && ComputeScriptCVarAccess(cvar->GetName(), cvar->GetFlags()) != ScriptCVarAccess::None ? cvar : nullptr;
}

// [rc4l] Whether a script may change the cvar, warning once for each engine cvar it tries.
bool Writable(FBaseCVar *cvar)
{
	if (ComputeScriptCVarAccess(cvar->GetName(), cvar->GetFlags()) == ScriptCVarAccess::ReadWrite) return true;
	static TMap<FName, bool> warned;
	if (warned.CheckKey(cvar->GetName()) == nullptr)
	{
		warned[cvar->GetName()] = true;
		Printf(TEXTCOLOR_ORANGE "A script tried to change %s, and FUA lets a script change only its own mod's cvars.\n", cvar->GetName());
	}
	return false;
}

void SetCVar(FBaseCVar *cvar, UCVarValue value, ECVarType type)
{
	if (Writable(cvar)) cvar->SetGenericRep(value, type);
}

} // namespace

DEFINE_ACTION_FUNCTION(_CVar, FindCVar)
{
	PARAM_PROLOGUE;
	PARAM_NAME(name);
	ACTION_RETURN_POINTER(Visible(FindCVar(name.GetChars(), nullptr)));
}

DEFINE_ACTION_FUNCTION(_CVar, GetCVar)
{
	PARAM_PROLOGUE;
	PARAM_NAME(name);
	PARAM_POINTER(player, player_t);
	FBaseCVar *cvar = FindCVar(name.GetChars(), nullptr);
	if (player != nullptr && cvar != nullptr && (cvar->GetFlags() & CVAR_USERINFO))
	{
		FBaseCVar **own = player->userinfo.CheckKey(name);
		cvar = own != nullptr ? *own : nullptr;
	}
	ACTION_RETURN_POINTER(Visible(cvar));
}

DEFINE_ACTION_FUNCTION(_CVar, GetInt)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	ACTION_RETURN_INT(self->GetGenericRep(CVAR_Int).Int);
}

DEFINE_ACTION_FUNCTION(_CVar, GetFloat)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	ACTION_RETURN_FLOAT(self->GetGenericRep(CVAR_Float).Float);
}

DEFINE_ACTION_FUNCTION(_CVar, GetString)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	ACTION_RETURN_STRING(FString(self->GetGenericRep(CVAR_String).String));
}

DEFINE_ACTION_FUNCTION(_CVar, GetDefaultInt)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	ACTION_RETURN_INT(self->GetGenericRepDefault(CVAR_Int).Int);
}

DEFINE_ACTION_FUNCTION(_CVar, GetDefaultFloat)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	ACTION_RETURN_FLOAT(self->GetGenericRepDefault(CVAR_Float).Float);
}

DEFINE_ACTION_FUNCTION(_CVar, GetDefaultString)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	ACTION_RETURN_STRING(FString(self->GetGenericRepDefault(CVAR_String).String));
}

DEFINE_ACTION_FUNCTION(_CVar, SetInt)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	PARAM_INT(value);
	UCVarValue v;
	v.Int = value;
	SetCVar(self, v, CVAR_Int);
	return 0;
}

DEFINE_ACTION_FUNCTION(_CVar, SetFloat)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	PARAM_FLOAT(value);
	UCVarValue v;
	v.Float = float(value);
	SetCVar(self, v, CVAR_Float);
	return 0;
}

DEFINE_ACTION_FUNCTION(_CVar, SetString)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	PARAM_STRING(value);
	UCVarValue v;
	v.String = value.GetChars();
	SetCVar(self, v, CVAR_String);
	return 0;
}

DEFINE_ACTION_FUNCTION(_CVar, GetRealType)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	ACTION_RETURN_INT(self->GetRealType());
}

DEFINE_ACTION_FUNCTION(_CVar, ResetToDefault)
{
	PARAM_SELF_STRUCT_PROLOGUE(FBaseCVar);
	if (Writable(self)) self->ResetToDefault();
	return 0;
}

} // namespace zs
