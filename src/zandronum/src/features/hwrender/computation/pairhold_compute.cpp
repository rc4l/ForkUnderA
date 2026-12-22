// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/pairhold_compute.h"

namespace zx { namespace hwrender {

int ComputeHeldActorShader(int wanted, bool wantedReady, int held, int heldMaterial, bool heldReadsRow, int material, int own)
{
	if (wantedReady) return wanted;
	return held != kNoHeldShader && (heldMaterial == material || !heldReadsRow) ? held : own;
}

uint64_t ComputeHeldKey(unsigned int actorId, int textureShader)
{
	return ((uint64_t)actorId << 32) | (uint32_t)(textureShader + 1);
}

bool ComputeHeldStale(unsigned int stamp, unsigned int now, unsigned int span)
{
	return now - stamp > span;
}

bool ComputeWithinPairBudget(double spentMs)
{
	return spentMs < kPairStepBudgetMs;
}

int ComputePairWorkers(int hardware)
{
	const int quarter = hardware / 4;
	return quarter < 1 ? 1 : quarter > 4 ? 4 : quarter;
}

std::vector<std::pair<int, int>> ComputePairAsks(const std::set<int> &bases, const std::vector<int> &materials)
{
	std::vector<std::pair<int, int>> asks;
	for (const int material : materials)
		for (const int base : bases)
			if (base >= 0 && material >= 0) asks.emplace_back(base, material);
	return asks;
}

}} // namespace zx::hwrender
