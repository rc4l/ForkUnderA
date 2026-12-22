// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The bar's tabs as menu items, added to the main menu or placed by a mod's MENUDEF, for a mod that hides the bar.

#ifndef ZX_MENUACTION_COMPUTE_H
#define ZX_MENUACTION_COMPUTE_H

#include <vector>

namespace zx
{

enum class MenuAction
{
	None,
	PlayOnline,
	Continue,
	Disconnect,
};

// [Doruk-Aksoy] Which action a menu name asks for, ignoring case: fua_PlayOnline, fua_Continue or fua_Disconnect.
MenuAction ComputeMenuActionFromName(const char *name);

// [Doruk-Aksoy] Whether an item opening this action is shown: Continue while there is a game to go back to, Disconnect while connected.
bool ComputeMenuActionShown(MenuAction action, bool continueShown, bool disconnect);

// [Doruk-Aksoy] `from` when it is selectable, else the next selectable index after it, wrapping, else `from`.
int ComputeSelectableFrom(const bool *selectable, int count, int from);

// [Doruk-Aksoy] One item of a list menu as the layout sees it: its y, whether it is a row (an item with an action), and its fua_ action.
struct MenuRowInfo
{
	int y;
	bool row;
	MenuAction action;
};

// [Doruk-Aksoy] One item of the laid-out menu: the menu's own item `source` moved to y, or with source -1 a new item for `added`.
struct MenuSlot
{
	int source;
	MenuAction added;
	int y;
};

// [Doruk-Aksoy] The main menu with the bar's tabs added, Continue and Disconnect above the first row and Play Online after it, or empty when nothing is added.
std::vector<MenuSlot> ComputeHeaderMenuSlots(bool barVisible, const std::vector<MenuRowInfo> &items, int linespacing);

// [Doruk-Aksoy] How far each item moves up so the rows below a hidden one close its gap.
std::vector<int> ComputeCollapsedRowShifts(const std::vector<MenuRowInfo> &items, const std::vector<bool> &hidden);

// [Doruk-Aksoy] The first letter of the label, lowercased, that no other item's hotkey takes, else 0.
int ComputeFreeHotkey(const char *label, const char *used);

} // namespace zx

#endif // ZX_MENUACTION_COMPUTE_H
