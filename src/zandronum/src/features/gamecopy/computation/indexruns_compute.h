// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Indices looked up for a list of keys where neighbours often repeat one, as thousands of sectors share a few sky boxes.

#ifndef ZX_INDEXRUNS_COMPUTE_H
#define ZX_INDEXRUNS_COMPUTE_H

#include <algorithm>
#include <climits>
#include <cstddef>
#include <vector>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] Equal neighbours from `first` on, up to the next run's, and the index last written for them.
template <class K> struct KeyRun { int first; K key; int index; };
const int kRunUnwritten = INT_MIN;

// [Doruk-Aksoy] The runs of equal neighbours in count keys, none of them written yet.
template <class K> void ComputeKeyRuns(const K *keys, int count, std::vector<KeyRun<K>> &runs)
{
	runs.clear();
	for (int i = 0; i < count; i++) if (i == 0 || keys[i] != keys[i - 1]) runs.push_back({ i, keys[i], kRunUnwritten });
}

// [Doruk-Aksoy] indexOf(key) written to out for each of count keys, asked once a run, and only the runs whose index changed since they were last written.
template <class K, class F> void ComputeRunIndices(std::vector<KeyRun<K>> &runs, int count, F indexOf, int *out)
{
	for (size_t r = 0; r < runs.size(); r++)
	{
		KeyRun<K> &run = runs[r];
		const int index = indexOf(run.key);
		if (index == run.index) continue;
		run.index = index;
		std::fill(out + run.first, out + (r + 1 < runs.size() ? runs[r + 1].first : count), index);
	}
}

}} // namespace zx::gamecopy

#endif // ZX_INDEXRUNS_COMPUTE_H
