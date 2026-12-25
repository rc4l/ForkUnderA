// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/tidreport_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>

namespace zx { namespace actorrefs {

namespace {

// [Doruk-Aksoy] "1 actor", "2 actors".
std::string Counted(size_t n, const char *what)
{
	return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
}

// [Doruk-Aksoy] Adds up the holders in [begin, end) that `wanted` keeps, by class.
template <class Wanted>
std::map<std::string, int> CountClasses(const std::vector<TidHolder> &holders, size_t begin, size_t end, Wanted wanted)
{
	std::map<std::string, int> counts;
	for (size_t i = begin; i < end; ++i)
		if (wanted(holders[i]))
			++counts[holders[i].cls];
	return counts;
}

// [Doruk-Aksoy] "DoomImp 3, Clip 1, and 2 more classes", the most common first and ties by name.
std::string ClassList(const std::map<std::string, int> &counts)
{
	std::vector<std::pair<std::string, int>> sorted(counts.begin(), counts.end());
	std::stable_sort(sorted.begin(), sorted.end(), [](const std::pair<std::string, int> &l, const std::pair<std::string, int> &r) { return l.second > r.second; });
	const size_t shown = std::min(sorted.size(), size_t(kTidClassesShown));
	std::string text;
	for (size_t i = 0; i < shown; ++i)
		text += (i != 0 ? ", " : "") + sorted[i].first + " " + std::to_string(sorted[i].second);
	if (shown < sorted.size())
		text += ", and " + std::to_string(sorted.size() - shown) + " more " + (sorted.size() - shown == 1 ? "class" : "classes");
	return text;
}

} // namespace

std::vector<std::string> ComputeTidReport(std::vector<TidHolder> holders, int lo, int hi)
{
	if (lo > hi)
		std::swap(lo, hi);
	holders.erase(std::remove_if(holders.begin(), holders.end(), [&](const TidHolder &h) { return h.tid == 0 || h.tid < lo || h.tid > hi; }), holders.end());
	std::stable_sort(holders.begin(), holders.end(), [](const TidHolder &l, const TidHolder &r) { return l.tid < r.tid; });

	std::vector<std::string> ranges, shared;
	size_t allTids = 0;
	for (size_t begin = 0; begin < holders.size();)
	{
		// [Doruk-Aksoy] One range: every TID within the gap of the one before, each TID's holders checked as it passes.
		size_t end = begin, tids = 0, fromMap = 0;
		while (end < holders.size() && (end == begin || int64_t(holders[end].tid) - holders[end - 1].tid <= kTidRangeGap))
		{
			size_t next = end, placed = 0;
			for (; next < holders.size() && holders[next].tid == holders[end].tid; ++next)
				placed += holders[next].fromMap ? 1 : 0;
			++tids;
			fromMap += placed;
			if (placed != 0 && placed != next - end)
				shared.push_back("  TID " + std::to_string(holders[end].tid) + " is shared: the map's "
					+ ClassList(CountClasses(holders, end, next, [](const TidHolder &h) { return h.fromMap; })) + "; given later "
					+ ClassList(CountClasses(holders, end, next, [](const TidHolder &h) { return !h.fromMap; })));
			end = next;
		}
		const int first = holders[begin].tid, last = holders[end - 1].tid;
		ranges.push_back("  " + std::to_string(first) + (first == last ? "" : ".." + std::to_string(last)) + ": " + Counted(end - begin, "actor") + " on "
			+ Counted(tids, "TID") + ", " + std::to_string(fromMap) + " from the map: "
			+ ClassList(CountClasses(holders, begin, end, [](const TidHolder &) { return true; })));
		allTids += tids;
		begin = end;
	}

	std::vector<std::string> lines;
	lines.push_back("fua_tids: " + Counted(holders.size(), "actor") + " on " + Counted(allTids, "TID") + " in " + Counted(ranges.size(), "range") + ", "
		+ std::to_string(shared.size()) + " shared by the map's actors and later ones");
	lines.insert(lines.end(), ranges.begin(), ranges.end());
	const size_t shown = std::min(shared.size(), size_t(kTidSharedShown));
	lines.insert(lines.end(), shared.begin(), shared.begin() + shown);
	if (shown < shared.size())
		lines.push_back("  and " + std::to_string(shared.size() - shown) + " more shared");
	return lines;
}

}} // namespace zx::actorrefs
