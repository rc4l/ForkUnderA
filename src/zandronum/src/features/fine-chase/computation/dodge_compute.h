// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a shot is about to hit a monster, and when and which way it has to start to be out of the way; lengths in sixteenths of a map unit.
#ifndef ZX_FINECHASE_DODGE_COMPUTE_H
#define ZX_FINECHASE_DODGE_COMPUTE_H

#include <cstdint>

namespace zx { namespace finechase {

struct Threat
{
	int tics;		// until it is nearest, 0 for no threat
	int side;		// the nearer way out of its path: 1 to the left of where it flies, -1 to the right
	int64_t need;	// how far out that is
};
// [Doruk-Aksoy] A shot as far from a monster as (dx, dy) from it to the monster, flying (vx, vy) a tic, that meets it when it passes nearer than reach; none that takes longer than most tics.
Threat ComputeThreat(int64_t dx, int64_t dy, int64_t vx, int64_t vy, int64_t reach, int most);

struct DodgeTimes { int from, until; };
// [Doruk-Aksoy] When it steps aside at this pace a tic, in level time: late, but in time if it can, and never before it could react.
DodgeTimes ComputeDodgeTimes(int now, const Threat &threat, int64_t pace);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_DODGE_COMPUTE_H
