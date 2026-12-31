// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smooth-steps/computation/stepglide_compute.h"

#include <algorithm>
#include <cstdint>

namespace zx { namespace smoothsteps {

int ComputeGlideTics(int stateTics, int stepScale)
{
	return std::min(std::max(stateTics, 1) * std::max(stepScale, 1), kMostGlideTics);
}

bool ComputeGlideOffsets(const StepGlide &glide, int tic, GlideOffset &begin, GlideOffset &end)
{
	const int gone = tic - glide.start;
	if (gone < 0 || gone >= glide.tics)
		return false;
	const int64_t left = glide.tics - gone;
	begin = { glide.x * left / glide.tics, glide.y * left / glide.tics, glide.z * left / glide.tics };
	end = { glide.x * (left - 1) / glide.tics, glide.y * (left - 1) / glide.tics, glide.z * (left - 1) / glide.tics };
	return true;
}

StepGlide ComputeStepGlide(const StepGlide &last, const int64_t ticStart[3], const int64_t from[3], const int64_t to[3], int tic, int tics)
{
	const StepGlide none = {};
	GlideOffset begin = {}, end = {};
	// [Doruk-Aksoy] A second step in one tic starts where the first did, and any other where the tic before left the monster drawn.
	const bool again = last.start == tic && ComputeGlideOffsets(last, tic, begin, end);
	if (!again)
	{
		begin = {};
		if (ComputeGlideOffsets(last, tic - 1, end, begin) == false)
			begin = {};
	}
	const int64_t *const at = again ? from : ticStart;
	const int64_t off[3] = { at[0] + begin.x - to[0], at[1] + begin.y - to[1], at[2] + begin.z - to[2] };
	for (const int64_t v : off)
		if (v < INT32_MIN || v > INT32_MAX)
			return none;
	return StepGlide{ (int32_t)off[0], (int32_t)off[1], (int32_t)off[2], tic, (uint8_t)tics };
}

bool ComputeTurnOffsets(const TurnGlide &glide, int tic, int32_t &begin, int32_t &end)
{
	const int gone = tic - glide.start;
	if (gone < 0 || gone >= glide.tics)
		return false;
	const int64_t left = glide.tics - gone;
	begin = (int32_t)(glide.off * left / glide.tics);
	end = (int32_t)(glide.off * (left - 1) / glide.tics);
	return true;
}

TurnGlide ComputeTurnGlide(const TurnGlide &last, uint32_t ticStart, uint32_t from, uint32_t to, int tic, int tics)
{
	int32_t begin = 0, end = 0;
	// [Doruk-Aksoy] A second turn in one tic starts where the first did, and any other where the tic before left the monster drawn.
	const bool again = last.start == tic && ComputeTurnOffsets(last, tic, begin, end);
	if (!again && !ComputeTurnOffsets(last, tic - 1, end, begin))
		begin = 0;
	return TurnGlide{ (int32_t)((again ? from : ticStart) + (uint32_t)begin - to), tic, (uint8_t)std::min(std::max(tics, 1), kMostTurnTics) };
}

}} // namespace zx::smoothsteps
