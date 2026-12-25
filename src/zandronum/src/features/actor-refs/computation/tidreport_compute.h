// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_TIDREPORT_COMPUTE_H
#define ZX_TIDREPORT_COMPUTE_H

#include <string>
#include <vector>

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] One actor holding a TID: its class, and whether the map placed it with that TID rather than something giving it later.
struct TidHolder
{
	int tid;
	const char *cls;
	bool fromMap;
};

// [Doruk-Aksoy] TIDs this close count as one range, so a pool with a few freed numbers stays one line.
constexpr int kTidRangeGap = 64;

// [Doruk-Aksoy] The most classes one line names and the most shared TIDs listed; the rest are counted.
constexpr int kTidClassesShown = 6;
constexpr int kTidSharedShown = 32;

// [Doruk-Aksoy] fua_tids' lines: a total, each range of TIDs from `lo` to `hi` in use with its holders' classes, and each TID a map's actor shares with a later one.
std::vector<std::string> ComputeTidReport(std::vector<TidHolder> holders, int lo, int hi);

}} // namespace zx::actorrefs

#endif
