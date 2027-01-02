// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] A paused menu waits for the next tic, 35 a second, except while it is being used.
#ifndef ZX_MENU_MENURATE_H
#define ZX_MENU_MENURATE_H

namespace zx
{

// [rc4l] Something was pressed, moved or held in an open menu.
void MenuTouched( );

bool MenuInUse( );

// [rc4l] The mouse is held down on the open menu.
bool MenuPressed( );

} // namespace zx

#endif // ZX_MENU_MENURATE_H
