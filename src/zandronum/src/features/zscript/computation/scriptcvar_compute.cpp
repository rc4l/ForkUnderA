// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/scriptcvar_compute.h"

#include <cctype>
#include <cstring>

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

namespace {

// [rc4l] The engine cvars a mod's script may read beyond the public ones: how menus behave and what the screen shows.
const char *const ListedCVars[] = {
	"m_use_mouse", "m_show_backbutton", "snd_menuvolume", "m_tooltip_delay", "m_tooltip_speed", "m_tooltip_lines",
	"m_tooltip_small", "m_tooltip_alpha", "m_tooltip_capratio", "silence_menu_scroll", "silence_menu_hover", "menu_overscroll",
	"screenblocks", "hud_scale", "st_scale", "con_scale", "crosshair", "crosshairscale", "crosshaircolor", "crosshairhealth",
	"crosshairgrow", "crosshairforce", "show_messages", "con_notifytime", "hud_althud", "language", "snd_sfxvolume", "snd_musicvolume",
};

bool SameName(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; a++, b++)
	{
		if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) return false;
	}
	return *a == *b;
}

// [rc4l] Whether a name says it holds a password, for the engine's that are not flagged as one.
bool NamesAPassword(const char *name)
{
	const char word[] = "password";
	const size_t len = std::strlen(name), wlen = sizeof(word) - 1;
	for (size_t i = 0; i + wlen <= len; i++)
	{
		size_t j = 0;
		while (j < wlen && std::tolower(static_cast<unsigned char>(name[i + j])) == word[j]) j++;
		if (j == wlen) return true;
	}
	return false;
}

} // namespace

bool ComputeEngineCVarListed(const char *name)
{
	for (const char *listed : ListedCVars) if (SameName(listed, name)) return true;
	return false;
}

ScriptCVarAccess ComputeScriptCVarAccess(const char *name, unsigned int flags)
{
	if ((flags & (CVAR_PASSWORD | CVAR_SENSITIVESERVERSETTING)) || NamesAPassword(name)) return ScriptCVarAccess::None;
	if (flags & CVAR_MOD) return ScriptCVarAccess::ReadWrite;
	if ((flags & (CVAR_SERVERINFO | CVAR_USERINFO)) || ComputeEngineCVarListed(name)) return ScriptCVarAccess::Read;
	return ScriptCVarAccess::None;
}

}} // namespace zx::zscript
