// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] See stockextras_compute.h.

#include "features/stock-extras/computation/stockextras_compute.h"

#include <cctype>
#include <cstddef>

namespace zx { namespace stockextras {

bool ComputeLoadStockExtra(const StockExtraIn &in)
{
	if (in.shareware) return false;
	if (in.dedicated) return true;
	if (in.connecting || in.noExtras || in.switchedOff) return false;
	if (in.gameInfoSays >= 0) return in.gameInfoSays != 0;
	return in.autoload;
}

std::string ComputeLegacyDoomFilter(const std::string &filter)
{
	static const std::string kNew = "doom.id.doom";
	if (filter.compare(0, kNew.size(), kNew) != 0) return std::string();
	return "doom.doom" + filter.substr(kNew.size());
}

int ComputeStockExtraIndex(const std::string &path)
{
	static const char *const kNames[kStockExtraCount] = { "lights.pk3", "brightmaps.pk3" };
	const size_t slash = path.find_last_of("/\\");
	std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
	for (char &c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
	for (int i = 0; i < kStockExtraCount; i++)
	{
		if (name == kNames[i]) return i;
	}
	return -1;
}

std::vector<std::string> ComputeStockExtraAuthStrings(const std::string &main, const std::vector<std::string> &extras)
{
	std::vector<std::string> out;
	const size_t count = extras.size();
	const size_t all = (size_t(1) << count) - 1;
	// [Doruk-Aksoy] Counting the left-out mask up from none puts the full set first and the main lumps alone last.
	for (size_t left = 0; left <= all; left++)
	{
		std::string s = main;
		for (size_t i = 0; i < count; i++)
		{
			if (!(left & (size_t(1) << i))) s += extras[i];
		}
		out.push_back(s);
	}
	return out;
}

}} // namespace zx::stockextras
