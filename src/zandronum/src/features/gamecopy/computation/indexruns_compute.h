// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Indices looked up for a list of keys where neighbours often repeat one, as thousands of sectors share a few sky boxes.

#ifndef ZX_INDEXRUNS_COMPUTE_H
#define ZX_INDEXRUNS_COMPUTE_H

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] indexOf(keys[i]) into out[i] for each of count keys, asked once for each run of equal neighbours.
template <class K, class F> void ComputeIndexRuns(const K *keys, int count, F indexOf, int *out)
{
	for (int i = 0; i < count; i++) out[i] = i > 0 && keys[i] == keys[i - 1] ? out[i - 1] : indexOf(keys[i]);
}

}} // namespace zx::gamecopy

#endif // ZX_INDEXRUNS_COMPUTE_H
