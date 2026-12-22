// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "menuaction_compute.h"

#include <cstddef>

namespace zx
{

namespace
{

bool SameName(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; ++a, ++b)
	{
		const char la = (*a >= 'A' && *a <= 'Z') ? static_cast<char>(*a - 'A' + 'a') : *a;
		const char lb = (*b >= 'A' && *b <= 'Z') ? static_cast<char>(*b - 'A' + 'a') : *b;
		if (la != lb)
			return false;
	}
	return *a == *b;
}

} // namespace

MenuAction ComputeMenuActionFromName(const char *name)
{
	if (name == NULL)
		return MenuAction::None;
	if (SameName(name, "fua_PlayOnline"))
		return MenuAction::PlayOnline;
	if (SameName(name, "fua_Continue"))
		return MenuAction::Continue;
	if (SameName(name, "fua_Disconnect"))
		return MenuAction::Disconnect;
	return MenuAction::None;
}

bool ComputeMenuActionShown(MenuAction action, bool continueShown, bool disconnect)
{
	switch (action)
	{
	case MenuAction::Continue:		return continueShown && !disconnect;
	case MenuAction::Disconnect:	return continueShown && disconnect;
	default:						return true;
	}
}

int ComputeSelectableFrom(const bool *selectable, int count, int from)
{
	if (selectable == NULL || from < 0 || from >= count || selectable[from])
		return from;

	for (int step = 1; step < count; ++step)
	{
		const int i = (from + step) % count;
		if (selectable[i])
			return i;
	}
	return from;
}

} // namespace zx
