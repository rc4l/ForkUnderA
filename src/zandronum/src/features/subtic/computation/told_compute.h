// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Who set each phase's own value, and how a client takes the values a server tells it beside those its own frames set.

#ifndef ZX_SUBTIC_TOLD_COMPUTE_H
#define ZX_SUBTIC_TOLD_COMPUTE_H

#include <cstdint>

#include "features/subtic/computation/phase_compute.h"

namespace zx { namespace subtic {

// [Doruk-Aksoy] Every phase's bit, phase k at bit k.
const uint32_t kAllPhaseBits = (1u << PHASE_Count) - 1u;

// [Doruk-Aksoy] One block of values as a server tells it: each phase's value, the phases it names, and those of them a frame set.
struct TimingTold
{
	const int32_t *values;
	uint32_t set;
	uint32_t frame;
};

// [Doruk-Aksoy] A phase's bit, every phase's for PHASE_All, none for a phase past the range.
uint32_t ComputePhaseBits(uint8_t phase);

// [Doruk-Aksoy] The phases a frame set last once phase is set: a frame's set marks it, a script's clears the mark.
uint32_t ComputeFrameSetAfter(uint32_t frameSet, uint8_t phase, bool scripted);

// [Doruk-Aksoy] The phases a client holds from its server once its own frame set phase, which stand over what the server told.
uint32_t ComputeToldAfterOwnSet(uint32_t told, uint8_t phase);

// [Doruk-Aksoy] Takes a told block into own (PHASE_Count values) and the told phases: a phase a frame set stays the client's where its own frame set it, a phase no longer told goes back to neutral; whether any value is off neutral.
bool ComputeTakeTold(int32_t own[PHASE_Count], uint32_t &told, uint32_t ownFrame, const TimingTold &block, int32_t neutral);

}} // namespace zx::subtic

#endif
