// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/controls-search/computation/menusearch_compute.h"

#include "menu/optionindent_compute.h"

#include <cstddef>

#include <algorithm>

namespace zx
{

namespace
{

// [Doruk-Aksoy] Menu classes that only draw more than the stock menu, so their rows act the same anywhere.
const char *const kDrawOnlyClasses[] = { "GameplayMenu", "CompatibilityMenu", "FUAControlsMenu", "FUAOptionsSearchMenu" };

// [Doruk-Aksoy] Menus whose rows are deleted and remade by a device change, which can come while the search shows them.
const char *const kRebuiltMenus[] = { "JoystickOptions" };

char Lower(char c)
{
	return ((c >= 'A') && (c <= 'Z')) ? static_cast<char>(c - 'A' + 'a') : c;
}

// [Doruk-Aksoy] Names compare without case, as FName does.
bool SameName(const std::string &a, const char *b)
{
	size_t i = 0;
	for (; (i < a.size()) && (b[i] != 0); ++i)
	{
		if (Lower(a[i]) != Lower(b[i]))
			return false;
	}
	return (i == a.size()) && (b[i] == 0);
}

template <size_t N>
bool Listed(const std::string &name, const char *const (&list)[N])
{
	for (size_t i = 0; i < N; ++i)
	{
		if (SameName(name, list[i]))
			return true;
	}
	return false;
}

// [Doruk-Aksoy] A whole menu without the blank lines at its ends.
void AddWholeMenu(std::vector<MenuHit> &hits, int menu, const std::vector<ControlRow> &rows)
{
	int first = 0, last = static_cast<int>(rows.size()) - 1;
	while ((first <= last) && (rows[first].kind == ControlRowKind::Spacer))
		++first;
	while ((last >= first) && (rows[last].kind == ControlRowKind::Spacer))
		--last;
	for (int i = first; i <= last; ++i)
		hits.push_back(MenuHit{ MenuHitKind::Row, menu, i });
}

} // namespace

std::vector<int> ComputeMenuWalk(const std::vector<std::vector<int>> &links, int start)
{
	std::vector<int> order;
	const int count = static_cast<int>(links.size());
	if ((start < 0) || (start >= count))
		return order;

	std::vector<bool> seen(links.size(), false);
	std::vector<int> stack(1, start);
	while (!stack.empty())
	{
		const int menu = stack.back();
		stack.pop_back();
		if (seen[menu])
			continue;
		seen[menu] = true;
		order.push_back(menu);

		const std::vector<int> &next = links[menu];
		for (size_t i = next.size(); i-- > 0;)
		{
			if ((next[i] >= 0) && (next[i] < count) && !seen[next[i]])
				stack.push_back(next[i]);
		}
	}
	return order;
}

bool ComputeMenuSearchable(const std::string &className, bool netgameOnly, bool requiresRcon, const std::string &menuName)
{
	if (netgameOnly || requiresRcon || Listed(menuName, kRebuiltMenus))
		return false;
	return className.empty() || Listed(className, kDrawOnlyClasses);
}

std::vector<MenuHit> ComputeMenuSearch(const std::vector<SearchMenu> &menus, const std::string &pattern)
{
	std::vector<MenuHit> hits;
	if (pattern.find_first_not_of(" \t") == std::string::npos)
		return hits;

	for (size_t m = 0; m < menus.size(); ++m)
	{
		const int menu = static_cast<int>(m);
		const size_t before = hits.size();
		const bool bTitled = !hits.empty();
		if (bTitled)
			hits.push_back(MenuHit{ MenuHitKind::Gap, menu, -1 });
		hits.push_back(MenuHit{ MenuHitKind::Title, menu, -1 });
		const size_t header = hits.size();

		if (ComputeControlPatternMatch(pattern, menus[m].title))
			AddWholeMenu(hits, menu, menus[m].rows);
		else
		{
			const std::vector<int> kept = ComputeControlFilter(menus[m].rows, pattern);
			for (size_t i = 0; i < kept.size(); ++i)
				hits.push_back(MenuHit{ MenuHitKind::Row, menu, kept[i] });
		}

		if (hits.size() == header)
			hits.resize(before);
	}
	return hits;
}

int ComputeMenuSearchRowIndent(int columnIndent, int labelWidth, int screenWidth, int cleanWidth, int cleanScale)
{
	const int own = ComputeOptionMenuIndent(labelWidth, screenWidth, cleanWidth, cleanScale);
	return (own > columnIndent) ? own : columnIndent;
}

namespace
{

char LowerCase(char c)
{
	return ((c >= 'A') && (c <= 'Z')) ? static_cast<char>(c - 'A' + 'a') : c;
}

// [rc4l] The rest of the word `typed` ends in, where it starts one of the text's words.
std::string RestOfWord(const std::string &text, const std::string &typed)
{
	for (size_t at = 0; at + typed.size() < text.size(); ++at)
	{
		if ((at > 0) && (text[at - 1] != ' '))
			continue;

		size_t same = 0;
		while ((same < typed.size()) && (LowerCase(text[at + same]) == LowerCase(typed[same])))
			++same;
		if (same < typed.size())
			continue;

		const size_t from = at + typed.size();
		const size_t end = std::min(text.find(' ', from), text.size());
		if (end > from)
			return text.substr(from, end - from);
	}
	return std::string();
}

} // namespace

std::string ComputeSearchCompletion(const std::vector<ControlRow> &rows, const std::string &typed)
{
	const size_t start = typed.find_first_not_of(' ');
	if (start == std::string::npos)
		return std::string();

	const std::string wanted = typed.substr(start);
	for (int pass = 0; pass < 2; ++pass)
	{
		for (size_t i = 0; i < rows.size(); ++i)
		{
			const std::string rest = RestOfWord((pass == 0) ? rows[i].label : rows[i].command, wanted);
			if (!rest.empty())
				return rest;
		}
	}
	return std::string();
}

SearchSpan ComputeSearchSpan(int labelsEnd, int valuesStart, int screenWidth, int scale)
{
	SearchSpan span;
	span.left = std::max(6 * scale, labelsEnd - 190 * scale);
	span.right = std::min(screenWidth - 14 * scale, valuesStart + 190 * scale);
	return span;
}

} // namespace zx
