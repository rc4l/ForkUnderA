// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/menu-style/computation/menupanel_compute.h"

namespace zx
{

MenuPanelLook ComputeDefaultMenuPanelLook()
{
	const PanelColor top = { 26, 28, 40, 236 };
	const PanelColor bottom = { 8, 9, 15, 248 };

	MenuPanelLook look;
	look.top = top;
	look.bottom = bottom;
	look.text = "White";
	return look;
}

} // namespace zx
