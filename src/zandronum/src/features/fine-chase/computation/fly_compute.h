// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a flyer of A_fua_Chase rises, sinks and dives in smooth curves, and how one leans into its turns.
#ifndef ZX_FINECHASE_FLY_COMPUTE_H
#define ZX_FINECHASE_FLY_COMPUTE_H

#include <cstdint>

namespace zx { namespace finechase {

// [Doruk-Aksoy] Its climb a tic after one that brings it nearer to a height this far up, never faster than most: it gathers speed over some tics and slows before it is there, all raw 16.16.
int64_t ComputeClimb(int64_t climb, int64_t gap, int64_t most);

// [Doruk-Aksoy] The height to fly at for one it wants, with the highest floor and the lowest ceiling on its way: over the floor first where not both fit.
int64_t ComputeFlyHeight(int64_t wanted, int64_t floor, int64_t ceiling, int64_t height, int64_t margin);

// [Doruk-Aksoy] Whether one that cruises this high over its target starts its dive, from so far off and seeing it: not from too near to come down in time.
bool ComputeDives(int64_t distance, int64_t cruise, bool sees);
const int kMostDiveTics = 140;
// [Doruk-Aksoy] How long a dive takes to come to a target so far off at this pace a tic.
int ComputeDiveTics(int64_t distance, int64_t pace);

// [Doruk-Aksoy] A lean kept from tic to tic: how fast it has turned of late and how far it leans, angle_t's units.
struct Bank
{
	int32_t rate = 0, lean = 0, before = 0;
	int tic = -1;
};
// [Doruk-Aksoy] The lean after a tic in which it turned this much, into the turn and never past most: all of it at six degrees a tic.
Bank ComputeBank(Bank bank, int32_t turned, int32_t most, int tic);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_FLY_COMPUTE_H
