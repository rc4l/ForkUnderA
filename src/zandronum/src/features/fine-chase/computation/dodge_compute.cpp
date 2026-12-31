// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/dodge_compute.h"

#include "features/fine-chase/computation/steer_compute.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace zx { namespace finechase {

namespace {

// [Doruk-Aksoy] Tics it takes to notice a shot, and to spare once it is out of the way.
const int kReact = 4, kSpare = 6;

} // namespace

Threat ComputeThreat(int64_t dx, int64_t dy, int64_t vx, int64_t vy, int64_t reach, int most)
{
	const Threat none = { 0, 0, 0 };
	const int64_t square = vx * vx + vy * vy, along = dx * vx + dy * vy;
	if (square == 0 || along <= 0 || along / square > most)
		return none;
	const int64_t off = (vx * dy - vy * dx) / ComputeAway(vx, vy);
	if (std::abs(off) >= reach)
		return none;
	return Threat{ std::max((int)(along / square), 1), off < 0 ? -1 : 1, reach - std::abs(off) };
}

DodgeTimes ComputeDodgeTimes(int now, const Threat &threat, int64_t pace)
{
	const int takes = (int)std::min<int64_t>(threat.need / std::max<int64_t>(pace, 1), 35);
	const int from = now + std::max(kReact, threat.tics - takes - kSpare);
	return DodgeTimes{ from, from + takes + kSpare };
}

}} // namespace zx::finechase
