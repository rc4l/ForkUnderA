// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Chunks of a list sorted by what its items write, moved so no two chunks write the same thing.

#ifndef ZX_JOBS_RUNSTART_COMPUTE_H
#define ZX_JOBS_RUNSTART_COMPUTE_H

namespace zx { namespace jobs {

// [Doruk-Aksoy] The first item at or past `at` whose key is not the one before it's, or `count`: a chunk [lo, hi) taken as [ComputeRunStart(lo), ComputeRunStart(hi)) holds each key whole.
template <class KeyOf> int ComputeRunStart(int at, int count, KeyOf keyOf)
{
	while (at > 0 && at < count && keyOf(at) == keyOf(at - 1)) at++;
	return at;
}

}} // namespace zx::jobs

#endif // ZX_JOBS_RUNSTART_COMPUTE_H
