// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-motion/computation/actormotion_compute.h"

#include <cstdint>

namespace zx { namespace actormotion {

namespace {

int64_t Magnitude(int64_t v)
{
	return v < 0 ? -v : v;
}

int64_t DivideRounded(int64_t value, int64_t by)
{
	const int64_t half = by / 2;
	return value < 0 ? -((-value + half) / by) : (value + half) / by;
}

int32_t Saturate(int64_t v)
{
	return v > INT32_MAX ? INT32_MAX : v < -INT32_MAX ? -INT32_MAX : (int32_t)v;
}

} // namespace

bool ComputeStepIsWalk(int64_t dx, int64_t dy, int64_t speed)
{
	const int64_t limit = Magnitude(speed);
	return Magnitude(dx) <= limit && Magnitude(dy) <= limit;
}

void ComputeRecordStep(MotionStep &step, int tic, const int64_t d[3], int stateTics)
{
	if (step.valid && step.tic == tic)
	{
		for (int i = 0; i < 3; ++i)
			step.d[i] += d[i];
		return;
	}
	const int gap = step.valid ? tic - step.tic : 0;
	step.interval = (gap > 0 && gap <= kMaxStepGap) ? gap : (stateTics > 0 ? stateTics : 1);
	for (int i = 0; i < 3; ++i)
		step.d[i] = d[i];
	step.tic = tic;
	step.valid = true;
}

void ComputeMotion(const MotionStep &step, int now, const int64_t vel[3], int32_t out[3])
{
	const int age = now - step.tic;
	const bool live = step.valid && step.interval > 0 && age >= 0 && age < step.interval;
	for (int i = 0; i < 3; ++i)
		out[i] = Saturate(vel[i] + (live ? DivideRounded(step.d[i], step.interval) : 0));
}

}} // namespace zx::actormotion
