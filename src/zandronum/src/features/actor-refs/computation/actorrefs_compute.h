// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORREFS_COMPUTE_H
#define ZX_ACTORREFS_COMPUTE_H

#include <cstddef>

#include "features/acs-handles/computation/handles_compute.h"

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] A TID argument at or below kRefMax names one actor by reference (a negated handle); the negatives above it are TIDs.
inline bool ComputeIsRef(int tid)
{
	return tid <= acshandles::kRefMax;
}

// [Doruk-Aksoy] The TID an argument that gives one actually gives: a value in the reference range gives none.
int ComputeGivenTid(int tid);

// [Doruk-Aksoy] Whether an actor answers a TID argument: a reference only its own actor, a TID every actor carrying it.
bool ComputeTidMatches(int tid, int actorTid, bool isNamedActor);

// [Doruk-Aksoy] Whether a refusal of `kind` still warns this map, given the kinds already warned; records it when it does.
bool ComputeWarnOnce(const char *kind, const char **warned, size_t &count, size_t capacity);

}} // namespace zx::actorrefs

#endif
