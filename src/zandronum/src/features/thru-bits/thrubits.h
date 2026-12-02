// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] features/thru-bits: UZDoom's ThruBits on our actors.
#ifndef ZX_THRUBITS_H
#define ZX_THRUBITS_H

#include "actor.h"
#include "features/thru-bits/computation/thrubits_compute.h"

static_assert(zx::thrubits::kThruActors == MF2_THRUACTORS && zx::thrubits::kThruGhost == MF2_THRUGHOST && zx::thrubits::kThruSpecies == MF6_THRUSPECIES &&
	zx::thrubits::kAllowThruFlags == MF7_ALLOWTHRUFLAGS && zx::thrubits::kAllowThruBits == MF8_ALLOWTHRUBITS, "features/thru-bits mirrors the flags");

namespace zx { namespace thrubits {

// [Doruk-Aksoy] Whether two actors pass through each other; a mover without ThruBits never reads the other's, which sit in its cold fields.
inline bool ActorsPass(const AActor *mover, const AActor *other)
{
	return mover->ThruBits != 0 && ComputeThruBitsPass(mover->ThruBits, mover->flags8.GetValue(), other->ThruBits, other->flags8.GetValue());
}

}} // namespace zx::thrubits

#endif
