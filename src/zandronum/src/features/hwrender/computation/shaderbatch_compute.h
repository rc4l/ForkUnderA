// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Shaders asked for together (a launch's GLDEFS programs): which of them to make, and all of them settled side by side rather than in turn.

#ifndef ZX_HWRENDER_SHADERBATCH_COMPUTE_H
#define ZX_HWRENDER_SHADERBATCH_COMPUTE_H

#include <cstddef>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "features/hwrender/computation/shadercache_compute.h"

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The places in a batch of `stages` and `texts` whose shader is neither kept in `cache` nor asked for earlier in the batch, each one to make once.
template <class Shader>
std::vector<int> ComputeShadersToMake(const ShaderCache<Shader> &cache, const std::vector<int> &stages, const std::vector<std::string> &texts)
{
	std::vector<int> out;
	std::set<std::string> asked;
	for (size_t i = 0; i < texts.size() && i < stages.size(); i++)
	{
		const std::string key = ComputeShaderCacheKey(stages[i], texts[i]);
		if (cache.kept.count(key) || !asked.insert(key).second) continue;
		out.push_back((int)i);
	}
	return out;
}

// [Doruk-Aksoy] `settled(i)` asked without waiting of each of `count` items not yet settled, round after round with `idle()` between, until all have, so each goes on to its next step (a GL shader's compile to its link) as soon as it can; returns the rounds taken.
template <class Settled, class Idle>
int ComputeSettleAll(int count, Settled settled, Idle idle)
{
	std::vector<char> done(count > 0 ? (size_t)count : 0, 0);
	int left = count > 0 ? count : 0, rounds = 0;
	while (left > 0)
	{
		rounds++;
		for (int i = 0; i < count; i++)
			if (!done[i] && settled(i)) { done[i] = 1; left--; }
		if (left > 0) idle();
	}
	return rounds;
}

// [Doruk-Aksoy] The first place at or after `from` of `count` that `ready(i)` says is not ready yet, so a batch is made in order as far as its inputs have come.
template <class Ready>
int ComputeReadyPrefix(int count, int from, Ready ready)
{
	int i = from < 0 ? 0 : from;
	while (i < count && ready(i)) i++;
	return i;
}

// [Doruk-Aksoy] How far a shader asked in the background has come.
enum class ShaderSettle { Compiling, Ready, Failed };

// [Doruk-Aksoy] Up to `most` of `pending`'s ready items handed to `keep` and every failed one dropped, in order, the rest left for a later call; returns how many were kept.
template <class Item, class Status, class Keep>
int ComputeKeepSettled(std::vector<Item> &pending, int most, Status status, Keep keep)
{
	int kept = 0;
	size_t left = 0;
	for (size_t i = 0; i < pending.size(); i++)
	{
		const ShaderSettle s = status(pending[i]);
		if (s == ShaderSettle::Failed) continue;
		if (s == ShaderSettle::Ready && kept < most) { keep(pending[i]); kept++; continue; }
		if (left != i) pending[left] = std::move(pending[i]);
		left++;
	}
	pending.erase(pending.begin() + (std::ptrdiff_t)left, pending.end());
	return kept;
}

// [Doruk-Aksoy] Workers for a pool translating `shaders` at once beside the thread that makes them, one per spare hardware thread as Diligent's compile pool has, none past the shaders' count.
int ComputeTranslateWorkers(int hardwareThreads, int shaders);

// [Doruk-Aksoy] Which of `shaders` GLDEFS shaders have every program in, given each program's shader in `owner` (-1 for one they all share, such as a vertex stage) and whether it has `settled` (one past its end has); none while a shared one is still out.
std::vector<bool> ComputeUserShadersSettled(int shaders, const std::vector<int> &owner, const std::vector<bool> &settled);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_SHADERBATCH_COMPUTE_H
