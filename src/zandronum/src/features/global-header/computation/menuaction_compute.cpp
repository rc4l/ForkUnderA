// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "menuaction_compute.h"

#include <cstddef>
#include <cstring>
#include <vector>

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

std::vector<MenuSlot> ComputeHeaderMenuSlots(bool barVisible, const std::vector<MenuRowInfo> &items, int linespacing)
{
	std::vector<MenuSlot> slots;
	if (barVisible)
		return slots;

	int first = -1, second = -1;
	for (size_t i = 0; i < items.size(); ++i)
	{
		// [Doruk-Aksoy] A menu that places any of the tabs itself is left as its author made it.
		if (items[i].action != MenuAction::None)
			return slots;
		if (!items[i].row)
			continue;
		if (first < 0)
			first = int(i);
		else if (second < 0)
			second = int(i);
	}
	if (first < 0)
		return slots;

	const int y0 = items[first].y;
	const int gap = (second >= 0) ? items[second].y - y0 : 0;
	const int s = (gap > 0) ? gap : linespacing;
	if (s <= 0)
		return slots;

	for (int i = 0; i < first; ++i)
		slots.push_back({ i, MenuAction::None, items[i].y });
	slots.push_back({ -1, MenuAction::Continue, y0 });
	slots.push_back({ -1, MenuAction::Disconnect, y0 + s });
	slots.push_back({ first, MenuAction::None, y0 + 2 * s });
	slots.push_back({ -1, MenuAction::PlayOnline, y0 + 3 * s });
	for (size_t i = size_t(first) + 1; i < items.size(); ++i)
		slots.push_back({ int(i), MenuAction::None, items[i].row ? items[i].y + 3 * s : items[i].y });
	return slots;
}

std::vector<int> ComputeCollapsedRowShifts(const std::vector<MenuRowInfo> &items, const std::vector<bool> &hidden)
{
	std::vector<int> shifts(items.size(), 0);
	int shift = 0;
	for (size_t i = 0; i < items.size(); ++i)
	{
		if (!items[i].row)
			continue;
		shifts[i] = shift;
		if (i >= hidden.size() || !hidden[i])
			continue;
		for (size_t j = i + 1; j < items.size(); ++j)
		{
			if (items[j].row)
			{
				shift += items[j].y - items[i].y;
				break;
			}
		}
	}
	return shifts;
}

int ComputeFreeHotkey(const char *label, const char *used)
{
	if (label == NULL)
		return 0;
	for (; *label != '\0'; ++label)
	{
		char c = *label;
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c - 'A' + 'a');
		if (c < 'a' || c > 'z')
			continue;
		if (used == NULL || strchr(used, c) == NULL)
			return c;
	}
	return 0;
}

} // namespace zx
