// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#pragma once

#include <cstdint>

namespace zx { namespace smoothsteps {

// [Doruk-Aksoy] A monster's last step drawn over the tics to its next one: how far behind the monster it is drawn as tic start begins, in raw 16.16, closing evenly over tics (0 for none).
struct StepGlide
{
	int32_t x, y, z;
	int32_t start;
	uint8_t tics;
};

// [Doruk-Aksoy] Most tics one step is drawn over, so a long pause after a step does not become a crawl.
const int kMostGlideTics = 16;

// [Doruk-Aksoy] The tics a step is drawn over, from what its state lasts and how many chase calls its length stands for.
int ComputeGlideTics(int stateTics, int stepScale);

struct GlideOffset
{
	int64_t x, y, z;
};

// [Doruk-Aksoy] How far from the monster it is drawn as a tic begins and ends; false once the step is over.
bool ComputeGlideOffsets(const StepGlide &glide, int tic, GlideOffset &begin, GlideOffset &end);

// [Doruk-Aksoy] The glide of a step taken in a tic, going on from where the last glide has the monster drawn: ticStart is where it stood as the tic began, from and to the step's ends.
StepGlide ComputeStepGlide(const StepGlide &last, const int64_t ticStart[3], const int64_t from[3], const int64_t to[3], int tic, int tics);

}} // namespace zx::smoothsteps
