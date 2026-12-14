// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] An actor's motion: its velocity plus the walking step a monster takes by position, for fua_GetActorMotion.

#ifndef ZX_ACTORMOTION_COMPUTE_H
#define ZX_ACTORMOTION_COMPUTE_H

#include <cstdint>

namespace zx { namespace actormotion {

// [Doruk-Aksoy] The ACS function number, compiled into mods, so it never moves.
enum { kGetActorMotion = 24015 };

// [Doruk-Aksoy] A gap between two steps longer than this many tics starts the interval afresh, as the walker stood in between.
const int kMaxStepGap = 35;

// [Doruk-Aksoy] A walker's last step: what it moved in raw fixed-point units, the tic it moved on, and the tics that step stands for.
struct MotionStep
{
	int64_t d[3] = { 0, 0, 0 };
	int tic = 0;
	int interval = 0;
	bool valid = false;
};

// [Doruk-Aksoy] Whether a move of (dx, dy) is a walking step of at most speed on each axis, and not a teleport a line crossed into.
bool ComputeStepIsWalk(int64_t dx, int64_t dy, int64_t speed);

// [Doruk-Aksoy] Records a step taken on tic: one on the last step's tic adds to it, and else its interval is the gap since that step, or stateTics (at least 1) after none or a long gap.
void ComputeRecordStep(MotionStep &step, int tic, const int64_t d[3], int stateTics);

// [Doruk-Aksoy] The velocity plus the step spread over the interval's tics from the one it was taken on, as scripts tick after actors, each axis rounded half away from zero and saturated to 32 bits.
void ComputeMotion(const MotionStep &step, int now, const int64_t vel[3], int32_t out[3]);

}} // namespace zx::actormotion

#endif
