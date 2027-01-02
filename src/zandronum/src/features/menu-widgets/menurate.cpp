// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/menurate.h"

#include "features/menu-widgets/computation/menumotion_compute.h"
#include "i_system.h"
#include "menu/menu.h"

namespace
{

unsigned g_LastInput;
bool g_Touched;

} // namespace

namespace zx
{

void MenuTouched( )
{
	g_LastInput = I_MSTime( );
	g_Touched = true;
}

bool MenuInUse( )
{
	return g_Touched && ( menuactive != MENU_Off ) && ( DMenu::CurrentMenu != NULL ) && ComputeMenuInUse( I_MSTime( ), g_LastInput );
}

bool MenuPressed( )
{
	return ( DMenu::CurrentMenu != NULL ) && DMenu::CurrentMenu->HasCapture( );
}

} // namespace zx
