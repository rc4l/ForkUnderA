// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The rounded card behind the prompts and panel menus, with the colour name of a prompt's text.

#ifndef ZX_MENUPANEL_COMPUTE_H
#define ZX_MENUPANEL_COMPUTE_H

#include "features/updater/computation/promptpanel_compute.h"

#include <string>

namespace zx
{

struct MenuPanelLook
{
	PanelColor top;
	PanelColor bottom;
	std::string text;
};

// [Doruk-Aksoy] The card as it shipped, before any lump.
MenuPanelLook ComputeDefaultMenuPanelLook();

} // namespace zx

#endif // ZX_MENUPANEL_COMPUTE_H
