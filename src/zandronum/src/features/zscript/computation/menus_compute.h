// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The pure parts of script menus, after UZDoom's menudef.cpp and FUiEvent: a MENUDEF item's arguments and the GUI event a script sees.
#ifndef ZS_MENUS_COMPUTE_H
#define ZS_MENUS_COMPUTE_H

#include <string>

namespace zs {

// [rc4l] The script class a MENUDEF option menu keyword names, as UZDoom finds it.
std::string ComputeMenuItemClassName(const char *keyword);

struct MenuIntArg
{
	bool Ok;
	int Value;
};

// [rc4l] The bits UZDoom sets on a font colour range given where an item takes an int, so the item tells it from a number.
constexpr int MenuColorRangeMark = 0x12340000;

// [rc4l] A MENUDEF item's int argument: true, false, a number in any base, or else a font colour range, fontColor being the one the text names and untranslated when it names none.
MenuIntArg ComputeMenuIntArg(const char *text, int fontColor, int untranslated);

// [rc4l] A MENUDEF item's float argument; false when the whole text is not one number.
bool ComputeMenuFloatArg(const char *text, double &value);

enum class MenuArgStep { Next, Done, TooMany, TooFew };

// [rc4l] What follows argument index of an item whose last is last: another after its comma, the end, or one of UZDoom's two errors.
MenuArgStep ComputeMenuArgStep(bool comma, unsigned index, unsigned last, bool nextOptional);

struct UiEventFields
{
	int Type;
	int KeyChar;
	int MouseX;
	int MouseY;
	bool IsShift;
	bool IsCtrl;
	bool IsAlt;
};

// [rc4l] A GUI event as a script's UiEvent holds it, as UZDoom's FUiEvent reads it; subtype keeps EGUIEvent's order, which both engines share.
UiEventFields ComputeUiEventFields(int subtype, int data1, int data2, int data3);

struct GuiEventData
{
	int Subtype;
	int Data1;
	int Data2;
	int Data3;
};

// [rc4l] The engine's GUI event that a script's UiEvent stands for, so the engine handles it as its own.
GuiEventData ComputeGuiEventData(const UiEventFields &ev);

} // namespace zs

#endif // ZS_MENUS_COMPUTE_H
