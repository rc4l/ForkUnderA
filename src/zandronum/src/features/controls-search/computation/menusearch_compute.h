// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A search across every option menu one menu leads to, so the Options menu finds a setting without its submenu being known.
#ifndef ZX_MENUSEARCH_COMPUTE_H
#define ZX_MENUSEARCH_COMPUTE_H

#include "features/controls-search/computation/controlfilter_compute.h"

#include <string>
#include <vector>

namespace zx
{

// [Doruk-Aksoy] The menus reachable from `start` by their links, each once, depth first in the order each menu lists them; empty for a start out of range.
std::vector<int> ComputeMenuWalk(const std::vector<std::vector<int>> &links, int start);

// [Doruk-Aksoy] Whether a search walks into a menu: one of the stock class or a class that only draws more, which no netgame or RCON gate guards and nothing rebuilds while another menu is open.
bool ComputeMenuSearchable(const std::string &className, bool netgameOnly, bool requiresRcon, const std::string &menuName);

// [Doruk-Aksoy] One menu as the search sees it: its title and its rows.
struct SearchMenu
{
	std::string title;
	std::vector<ControlRow> rows;
};

// [Doruk-Aksoy] A blank line between menus, a menu's title, or one of its rows.
enum class MenuHitKind
{
	Gap,
	Title,
	Row,
};

struct MenuHit
{
	MenuHitKind kind;
	int menu;
	int row;
};

// [Doruk-Aksoy] What a search across menus shows: each menu holding a match under its title, all of it when the title matches, a gap between menus, nothing for a blank search.
std::vector<MenuHit> ComputeMenuSearch(const std::vector<SearchMenu> &menus, const std::string &pattern);

// [Doruk-Aksoy] Where a found row's label ends on screen: the search's column, or further right where the label needs it, so no row moves with what else the search shows.
int ComputeMenuSearchRowIndent(int columnIndent, int labelWidth, int screenWidth, int cleanWidth, int cleanScale);

// [rc4l] What is left of the word being typed, from the first of these rows with a word that starts with all that is typed, in its label or else in its command.
std::string ComputeSearchCompletion(const std::vector<ControlRow> &rows, const std::string &typed);

// [rc4l] How far the search box and its headings reach on screen, for labels that end and values that start here, at `scale` pixels to the menu's own.
struct SearchSpan
{
	int left;
	int right;
};

SearchSpan ComputeSearchSpan(int labelsEnd, int valuesStart, int screenWidth, int scale);

} // namespace zx

#endif // ZX_MENUSEARCH_COMPUTE_H
