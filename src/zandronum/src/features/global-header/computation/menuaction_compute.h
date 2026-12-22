// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The bar's tabs as menu names a mod's own MENUDEF opens, so a mod with the bar hidden keeps them.

#ifndef ZX_MENUACTION_COMPUTE_H
#define ZX_MENUACTION_COMPUTE_H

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

} // namespace zx

#endif // ZX_MENUACTION_COMPUTE_H
