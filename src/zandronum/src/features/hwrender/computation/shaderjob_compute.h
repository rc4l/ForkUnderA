// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A shader made off the frames by whichever thread gets to it first: a worker in its turn, or a draw that cannot wait for that turn.

#ifndef ZX_HWRENDER_SHADERJOB_COMPUTE_H
#define ZX_HWRENDER_SHADERJOB_COMPUTE_H

#include <atomic>
#include <functional>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] A job's state: waiting for a thread, being made, or made.
enum { kShaderJobQueued, kShaderJobMaking, kShaderJobMade };

// [Doruk-Aksoy] Whether the caller is the one thread that takes job `state` from queued to being made.
bool ComputeClaimShaderJob(std::atomic<int> &state);

// [Doruk-Aksoy] A worker's turn at job `state`: made by `make` if no thread took it yet; returns whether this one did.
bool ComputeShaderJobInTurn(std::atomic<int> &state, const std::function<void()> &make);

// [Doruk-Aksoy] Job `state` needed now: made here by `make` if no thread took it yet, else waited for with `idle()` between looks; returns whether this thread made it.
bool ComputeShaderJobNow(std::atomic<int> &state, const std::function<void()> &make, const std::function<void()> &idle);

// [Doruk-Aksoy] Whether job `state` is made, so what it made can be read.
bool ComputeShaderJobMade(const std::atomic<int> &state);

// [Doruk-Aksoy] The job of `n` a free worker takes next: a `wanted` queued one first, else the first queued; -1 when none is queued.
int ComputeNextShaderJob(const std::atomic<int> *state, const std::atomic<bool> *wanted, int n);

// [Doruk-Aksoy] How many workers make a batch of `jobs` behind the frames: the hardware threads less the main and game threads', at least one, never more than the jobs.
int ComputeShaderJobWorkers(int hardwareThreads, int jobs);

// [Doruk-Aksoy] Up to `most` (all for a negative one) of the asks `ready` marks and `taken` does not (an ask past its end is not taken), in order; `left` says more wait for a later call.
std::vector<int> ComputeAsksToTake(const std::vector<bool> &ready, const std::vector<bool> &taken, int most, bool &left);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_SHADERJOB_COMPUTE_H
