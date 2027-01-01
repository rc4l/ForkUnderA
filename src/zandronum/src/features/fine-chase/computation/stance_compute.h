// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What an A_fua_Chase walker does about a target it sees: how long it may line a shot up, when it backs away and which way it sidesteps.
#ifndef ZX_FINECHASE_STANCE_COMPUTE_H
#define ZX_FINECHASE_STANCE_COMPUTE_H

#include <cstdint>

namespace zx { namespace finechase {

// [Doruk-Aksoy] What it turns at most between two chase calls, from a rate a tic where 0 is no limit: half a turn reaches anything.
uint32_t ComputeTurnMost(uint32_t rate, int tics);

// [Doruk-Aksoy] Chase calls it may stand and line a shot up for: what a still target takes, and two more for one that runs round it.
uint8_t ComputeAimCalls(uint32_t apart, uint32_t turn);

// [Doruk-Aksoy] Whether it backs away: from a target nearer than it keeps, and on for its set time, but never past half as far again.
bool ComputeBacks(bool backing, bool timeOver, int64_t distance, int64_t keep);

// [Doruk-Aksoy] One stretch of sidestepping: the side, 0 for walking straight at the target, and the tics it lasts.
struct Leg
{
	int side;
	int tics;
};
// [Doruk-Aksoy] The stretch after one to lastSide, from a random byte: mostly the other side, sometimes the same again and sometimes straight.
Leg ComputeLeg(int roll, int lastSide);

// [Doruk-Aksoy] How far off the way to its target it sidesteps, all distances in one unit: wide where it keeps its distance, narrower further off, and always closing in if it keeps none.
int32_t ComputeStrafe(int side, int64_t distance, int64_t keep, int64_t reach);

// [Doruk-Aksoy] The offsets from the way to its target to try in turn while backing away, on the side it leans to first; none lead towards the target.
const int kBackTries = 5;
int32_t ComputeBackTry(int side, int k);

// [Doruk-Aksoy] Whether a time set in this level is over; one further ahead than any is left from another level's clock.
bool ComputeTimeOver(int until, int now, int longest);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_STANCE_COMPUTE_H
