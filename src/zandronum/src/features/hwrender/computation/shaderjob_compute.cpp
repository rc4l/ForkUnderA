// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/shaderjob_compute.h"

#include <cstddef>

namespace zx { namespace hwrender {

bool ComputeClaimShaderJob(std::atomic<int> &state)
{
	int queued = kShaderJobQueued;
	return state.compare_exchange_strong(queued, kShaderJobMaking, std::memory_order_acq_rel);
}

bool ComputeShaderJobInTurn(std::atomic<int> &state, const std::function<void()> &make)
{
	if (!ComputeClaimShaderJob(state)) return false;
	make();
	state.store(kShaderJobMade, std::memory_order_release);
	return true;
}

bool ComputeShaderJobNow(std::atomic<int> &state, const std::function<void()> &make, const std::function<void()> &idle)
{
	if (ComputeShaderJobInTurn(state, make)) return true;
	while (state.load(std::memory_order_acquire) != kShaderJobMade) idle();
	return false;
}

bool ComputeShaderJobMade(const std::atomic<int> &state) { return state.load(std::memory_order_acquire) == kShaderJobMade; }

int ComputeNextShaderJob(const std::atomic<int> *state, const std::atomic<bool> *wanted, int n)
{
	int first = -1;
	for (int i = 0; i < n; i++)
	{
		if (state[i].load(std::memory_order_acquire) != kShaderJobQueued) continue;
		if (wanted[i].load(std::memory_order_acquire)) return i;
		if (first < 0) first = i;
	}
	return first;
}

int ComputeShaderJobWorkers(int hardwareThreads, int jobs)
{
	int workers = hardwareThreads - 2;
	if (workers < 1) workers = 1;
	if (workers > jobs) workers = jobs;
	return workers > 0 ? workers : 0;
}

std::vector<int> ComputeAsksToTake(const std::vector<bool> &ready, const std::vector<bool> &taken, int most, bool &left)
{
	std::vector<int> out;
	for (size_t i = 0; i < ready.size(); i++)
		if (ready[i] && (i >= taken.size() || !taken[i])) out.push_back((int)i);
	left = most >= 0 && out.size() > (size_t)most;
	if (left) out.resize((size_t)most);
	return out;
}

}} // namespace zx::hwrender
