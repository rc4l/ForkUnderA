// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Search rows: Customize Controls narrows its key list, and the Options menu, or a mod's with fua_Search, finds rows in every option menu it leads to.
#ifndef ZX_CONTROLSMENU_H
#define ZX_CONTROLSMENU_H

struct FOptionMenuDescriptor;

namespace zx
{

// [Doruk-Aksoy] Gives the controls menu the searchable class unless its MENUDEF already chose one of its own.
void ControlsSearch_Install( FOptionMenuDescriptor *desc );

// [Doruk-Aksoy] Gives the Options menu, and each menu with fua_Search, the search across option menus unless its MENUDEF already chose a class of its own.
void OptionsSearch_Install( );

} // namespace zx

#endif // ZX_CONTROLSMENU_H
