// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehthing_compute.h"

#include <cctype>
#include <climits>
#include <cstddef>
#include <cstdlib>

namespace zx { namespace mbf21 {

bool ComputeDehNumber(const char *text, int64_t &value, char **end)
{
	value = (int64_t)strtoll(text, end, 10);
	return value >= INT_MIN && value <= (int64_t)UINT_MAX;
}

unsigned ComputeDehBloodColor(long value)
{
	static const unsigned kColors[] = {
		0,			// 0 - red, Doom's own
		0xffcccccc,	// 1 - grey
		0xff63af57,	// 2 - green
		0xff6357af,	// 3 - blue
		0xffffd300,	// 4 - yellow
		0xff333333,	// 5 - black
		0xffff30ff,	// 6 - purple
		0xffffffff,	// 7 - white
		0xffff8000,	// 8 - orange
	};
	return (value < 0 || value > 8) ? 0u : kColors[value];
}

int ComputeHealthBonusMax(int maxAmount, int dehMaxHealth, bool dehHealthCompat)
{
	if (maxAmount >= 0)
		return maxAmount;
	return dehHealthCompat ? dehMaxHealth : dehMaxHealth * 2;
}

bool ComputeAutomapDrawsKey(bool isKey, bool isDehackedPickup, bool replaceeIsKey)
{
	return isDehackedPickup ? replaceeIsKey : isKey;
}

bool ComputeDropsItems(bool dehackedThing, bool alreadyDropped)
{
	return !dehackedThing || !alreadyDropped;
}

std::string ComputeDehPickupMessage(const char *mnemonic)
{
	return (mnemonic[0] == '$') ? std::string(mnemonic) : "$" + std::string(mnemonic);
}

static bool dehthing_SameText(const std::string &a, const std::string &b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i)
		if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
			return false;
	return true;
}

std::string ComputeDehPickupTag(const std::vector<DehTagDonor> &donors, const std::string &pickupMessage)
{
	std::string found;
	for (const DehTagDonor &d : donors)
	{
		if (d.tag.empty() || !dehthing_SameText(d.pickupMessage, pickupMessage))
			continue;
		if (found.empty())
			found = d.tag;
		else if (!dehthing_SameText(found, d.tag))
			return std::string();
	}
	return found;
}

int ComputeDehStandIn(const std::vector<DehStandIn> &items, DehItemKind kind, const std::string &pickupMessage)
{
	int found = -1;
	if (kind == DEH_ITEM_NONE)
		return -1;
	for (size_t i = 0; i < items.size(); ++i)
	{
		if (items[i].kind != kind || !dehthing_SameText(items[i].pickupMessage, pickupMessage))
			continue;
		if (found >= 0)
			return -1;
		found = (int)i;
	}
	return found;
}

std::vector<DehFlagName> ComputeDehFlagNames(const char *text)
{
	static const char kParts[] = ",+| \t\f\r\n";
	std::vector<DehFlagName> out;
	const std::string line = (text != NULL) ? text : "";
	for (size_t at = line.find_first_not_of(kParts); at != std::string::npos; at = line.find_first_not_of(kParts, at))
	{
		const size_t end = line.find_first_of(kParts, at);
		std::string word = line.substr(at, (end == std::string::npos) ? end : end - at);
		at = (end == std::string::npos) ? line.size() : end;
		DehFlagName flag;
		flag.set = word[0] != '-';
		if (!flag.set)
			word.erase(0, 1);
		const size_t dot = word.find('.');
		if (dot != std::string::npos)
		{
			flag.group = word.substr(0, dot);
			word.erase(0, dot + 1);
		}
		flag.name = word;
		if (!flag.name.empty())
			out.push_back(flag);
	}
	return out;
}

}} // namespace zx::mbf21
