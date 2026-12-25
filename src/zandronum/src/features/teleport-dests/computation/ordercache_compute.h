// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The few things a long search finds, kept in its order until something joins or leaves them.
#ifndef ZX_ORDERCACHE_COMPUTE_H
#define ZX_ORDERCACHE_COMPUTE_H

#include <vector>

template <class T> class ZxOrderCache
{
public:
	// [Doruk-Aksoy] The next question searches again.
	void Forget()
	{
		known = false;
		items.clear();
	}

	// [Doruk-Aksoy] The first item match accepts, or none; search(items) fills the list when it is not known.
	template <class Search, class Match> T ComputeFirst(Search search, Match match, T none)
	{
		if (!known)
		{
			items.clear();
			search(items);
			known = true;
		}
		for (const T &item : items)
			if (match(item))
				return item;
		return none;
	}

private:
	std::vector<T> items;
	bool known = false;
};

#endif
