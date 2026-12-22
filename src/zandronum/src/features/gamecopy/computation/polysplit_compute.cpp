// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/polysplit_compute.h"

#include <algorithm>

namespace zx { namespace gamecopy {

int ComputePolySegSide(bool v1On, bool v2On, int side1, int side2, int centerSide)
{
	// [Doruk-Aksoy] A seg on the partition goes with the polyobject's center, since doors are built flush with their tracks.
	if (v1On) return v2On ? centerSide : side2;
	if (v2On) return side1;
	return side1 != side2 ? kPolySegSplit : side1;
}

std::vector<int> ComputeFrameSubsectors(const std::vector<int> &ticSubs, const std::vector<RebuiltSub> &rebuilt)
{
	std::vector<int> out;
	for (int s : ticSubs)
	{
		const auto at = std::find_if(rebuilt.begin(), rebuilt.end(), [s](const RebuiltSub &r) { return r.sub == s; });
		if (at == rebuilt.end() || at->holds) out.push_back(s);
	}
	for (const RebuiltSub &r : rebuilt)
		if (r.holds && std::find(out.begin(), out.end(), r.sub) == out.end()) out.push_back(r.sub);
	return out;
}

}} // namespace zx::gamecopy
