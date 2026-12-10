// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/menus_compute.h"

#include <cstdlib>

namespace zs {

namespace {

// [rc4l] d_gui.h's EGUIEvent and GUIKeyModifiers, which the test holds these to.
constexpr int GuiNone = 0, GuiKeyUp = 3, GuiChar = 4;
constexpr int ModShift = 1, ModCtrl = 2, ModAlt = 4;

bool SameWord(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; a++, b++)
	{
		const char la = *a >= 'A' && *a <= 'Z' ? char(*a + 32) : *a;
		const char lb = *b >= 'A' && *b <= 'Z' ? char(*b + 32) : *b;
		if (la != lb) return false;
	}
	return *a == *b;
}

} // namespace

std::string ComputeMenuItemClassName(const char *keyword)
{
	return std::string("OptionMenuItem") + keyword;
}

MenuIntArg ComputeMenuIntArg(const char *text, int fontColor, int untranslated)
{
	if (SameWord(text, "true")) return { true, 1 };
	if (SameWord(text, "false")) return { true, 0 };
	char *end;
	const long long value = std::strtoll(text, &end, 0);
	if (*end == '\0') return { true, int(value) };
	if (fontColor == untranslated && !SameWord(text, "untranslated")) return { false, 0 };
	return { true, fontColor | MenuColorRangeMark };
}

bool ComputeMenuFloatArg(const char *text, double &value)
{
	char *end;
	value = std::strtod(text, &end);
	return *end == '\0';
}

MenuArgStep ComputeMenuArgStep(bool comma, unsigned index, unsigned last, bool nextOptional)
{
	if (comma) return index == last ? MenuArgStep::TooMany : MenuArgStep::Next;
	return index < last && !nextOptional ? MenuArgStep::TooFew : MenuArgStep::Done;
}

UiEventFields ComputeUiEventFields(int subtype, int data1, int data2, int data3)
{
	UiEventFields ev = { subtype, 0, 0, 0, false, false, false };
	if (subtype == GuiNone) return ev;
	if (subtype == GuiChar)
	{
		ev.KeyChar = data1;
		ev.IsAlt = data2 != 0;
		return ev;
	}
	if (subtype <= GuiKeyUp) ev.KeyChar = data1;
	else
	{
		ev.MouseX = data1;
		ev.MouseY = data2;
	}
	ev.IsShift = (data3 & ModShift) != 0;
	ev.IsCtrl = (data3 & ModCtrl) != 0;
	ev.IsAlt = (data3 & ModAlt) != 0;
	return ev;
}

GuiEventData ComputeGuiEventData(const UiEventFields &ev)
{
	const int mods = (ev.IsShift ? ModShift : 0) | (ev.IsCtrl ? ModCtrl : 0) | (ev.IsAlt ? ModAlt : 0);
	if (ev.Type == GuiNone) return { ev.Type, 0, 0, 0 };
	if (ev.Type == GuiChar) return { ev.Type, ev.KeyChar, ev.IsAlt ? 1 : 0, 0 };
	if (ev.Type <= GuiKeyUp) return { ev.Type, ev.KeyChar, ev.KeyChar, mods };
	return { ev.Type, ev.MouseX, ev.MouseY, mods };
}

} // namespace zs
