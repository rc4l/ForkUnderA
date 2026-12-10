// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/nativestatus_compute.h"

#include <cctype>
#include <cstring>
#include <iterator>

namespace zs {

namespace {

// [rc4l] NetsafeZScript's never-bound surfaces first, then the stubs that only change what is drawn or heard; the tracker reads this table.
const NativeRule Rules[] = {
	{ "OptionMenuItemCommand", "DoCommand", NativeStatus::Refused },
	{ "CVar", "SaveConfig", NativeStatus::Refused },
	{ "SavegameManager", "*", NativeStatus::Refused },
	{ "LevelLocals", "MakeAutoSave", NativeStatus::Refused },
	{ "LevelLocals", "MakeScreenShot", NativeStatus::Refused },
	{ "KeyBindings", "SetBind", NativeStatus::Refused },
	{ "KeyBindings", "UnbindACommand", NativeStatus::Refused },
	{ "JoystickConfig", "Set*", NativeStatus::Refused },
	{ "JoystickConfig", "Reset", NativeStatus::Refused },
	{ "MoviePlayer", "*", NativeStatus::Refused },
	{ "Screen", "*", NativeStatus::StubCosmetic },
	{ "Canvas", "*", NativeStatus::StubCosmetic },
	{ "Shape2D", "*", NativeStatus::StubCosmetic },
	{ "Shape2DTransform", "*", NativeStatus::StubCosmetic },
	{ "Font", "*", NativeStatus::StubCosmetic },
	{ "BrokenLines", "*", NativeStatus::StubCosmetic },
	{ "PPShader", "*", NativeStatus::StubCosmetic },
	{ "System", "StopMusic", NativeStatus::StubCosmetic },
	{ "System", "StopAllSounds", NativeStatus::StubCosmetic },
	{ "Console", "HideConsole", NativeStatus::StubCosmetic },
};

bool SameText(const char *a, const char *b, size_t n)
{
	for (size_t i = 0; i < n; i++)
	{
		if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
		if (a[i] == '\0') return true;
	}
	return true;
}

} // namespace

const NativeRule *ComputeNativeRules(int &count)
{
	count = int(std::size(Rules));
	return Rules;
}

bool ComputeRuleMatches(const NativeRule &rule, const char *owner, const char *name)
{
	if (!SameText(rule.owner, owner, std::strlen(rule.owner) + 1)) return false;
	const size_t len = std::strlen(rule.name);
	if (len > 0 && rule.name[len - 1] == '*') return SameText(rule.name, name, len - 1);
	return SameText(rule.name, name, len + 1);
}

NativeStatus ComputeNativeStatus(const char *owner, const char *name, bool exported, bool uiScope)
{
	int count;
	const NativeRule *rules = ComputeNativeRules(count);
	for (int i = 0; i < count; i++)
	{
		if (rules[i].status == NativeStatus::Refused && ComputeRuleMatches(rules[i], owner, name)) return NativeStatus::Refused;
	}
	if (exported) return NativeStatus::Bound;
	if (uiScope) return NativeStatus::StubCosmetic;
	for (int i = 0; i < count; i++)
	{
		if (ComputeRuleMatches(rules[i], owner, name)) return rules[i].status;
	}
	return NativeStatus::StubGameplay;
}

const char *ComputeNativeStatusName(NativeStatus status)
{
	switch (status)
	{
	case NativeStatus::Bound: return "bound";
	case NativeStatus::StubCosmetic: return "stub-cosmetic";
	case NativeStatus::StubGameplay: return "stub-gameplay";
	default: return "refused";
	}
}

} // namespace zs
