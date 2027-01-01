// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a monster that tracks imperfectly errs, and how one of a group picks its own way and side; ways' costs are the smart chase's, 5 a cell.
#ifndef ZX_FINECHASE_ROAM_COMPUTE_H
#define ZX_FINECHASE_ROAM_COMPUTE_H

#include <cstdint>

namespace zx { namespace finechase {

// [Doruk-Aksoy] A monster's own share, 0 to 100, of a class's range, the same for the same seed.
int ComputeOwnShare(int least, int most, uint32_t seed);

// [Doruk-Aksoy] What a wrong turn of a monster this imperfect costs to walk before it notices.
struct AstrayCost { int least, most; };
AstrayCost ComputeAstrayCost(int error);
// [Doruk-Aksoy] Whether it may take one now, by a roll of 0 to 99: each only after it got as much nearer as the last one cost, so it always arrives.
bool ComputeStrays(int error, int roll, int here, int mark, int lastCost);
// [Doruk-Aksoy] How far from its target the place may lie that it takes for the target's own, under half the way there and 0 for no error.
int ComputeRoughReach(int error, int here);
// [Doruk-Aksoy] How long it stands and looks round, by a roll from 0 on: within the class's own range, 0 for never, or with least under 0 by how imperfect it is.
int ComputePauseTics(int error, int least, int most, int roll);
// [Doruk-Aksoy] Where it looks then, off the way it faced: to one side for the first half and to the other for the rest.
int32_t ComputeLookRound(int gone, int tics, int side);

// [Doruk-Aksoy] How much longer than the shortest a way may be for one of a group to take it.
int ComputeFlankMore(int here);
// [Doruk-Aksoy] How far off the straight line to its target one of a group walks, its own side and amount by the seed and less the nearer it is, distance in map units.
int32_t ComputeLean(uint32_t seed, int64_t distance);

// [Doruk-Aksoy] The most tics a walk of so many cells may take before it is given up, stride in sixteenths a chase call and tics from one call to the next.
int ComputeTripTics(int cells, int64_t stride, int tics);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_ROAM_COMPUTE_H
