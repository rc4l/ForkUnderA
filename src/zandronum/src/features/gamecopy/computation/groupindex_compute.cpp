// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/groupindex_compute.h"

namespace zx { namespace gamecopy {

void ComputeGroupIndex(const int *key, const int *value, int count, int keys, std::vector<int> &start, std::vector<int> &entries)
{
	start.assign(keys > 0 ? keys + 1 : 1, 0);
	for (int i = 0; i < count; i++)
		if (key[i] >= 0 && key[i] < keys) start[key[i] + 1]++;
	for (int k = 0; k < keys; k++) start[k + 1] += start[k];
	entries.resize(start[keys > 0 ? keys : 0]);
	std::vector<int> next(start.begin(), start.end() - 1);
	for (int i = 0; i < count; i++)
		if (key[i] >= 0 && key[i] < keys) entries[next[key[i]]++] = value[i];
}

void ComputeGroupMembers(const int *keys, int count, const std::vector<int> &start, const std::vector<int> &entries, std::vector<unsigned> &visit, unsigned serial,
	std::vector<int> &out)
{
	for (int i = 0; i < count; i++)
	{
		const int k = keys[i];
		if (k < 0 || k + 1 >= (int)start.size()) continue;
		for (int e = start[k]; e < start[k + 1]; e++)
		{
			const int v = entries[e];
			if (v < 0 || v >= (int)visit.size() || visit[v] == serial) continue;
			visit[v] = serial;
			out.push_back(v);
		}
	}
}

}} // namespace zx::gamecopy
