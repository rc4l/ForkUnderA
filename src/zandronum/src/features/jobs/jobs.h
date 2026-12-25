// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine's one job pool, for work a frame splits across threads.

#ifndef ZX_JOBS_H
#define ZX_JOBS_H

#include "features/jobs/computation/jobpool_compute.h"

namespace zx { namespace jobs {

// [rc4l] The pool, its workers set by fua_jobs_threads (-1 picks by the machine) and resized on the next call after it changes, except in a browser, where the main thread may not wait for them; call it only from the main thread, between jobs.
JobPool &Pool();

// [Doruk-Aksoy] The game thread's own pool, its workers set by fua_jobs_tic_threads (-1 picks by the machine, at most 3), for reads a tic splits beside the frames; call it only from the thread running tics, between jobs.
JobPool &TicPool();

// [Doruk-Aksoy] A second pool for the main thread, as large as Pool, for a job it Begins and goes on beside, its own jobs on Pool meanwhile; call it only from the main thread.
JobPool &BesidePool();

// [Doruk-Aksoy] The most workers Pool and BesidePool take from here on, negative for no limit; TicPool and a count set by fua_jobs_threads stay as they are, and only the main thread calls it, between frames.
void LimitFrameWorkers(int most);
// [Doruk-Aksoy] Whether a limit is on, for the main thread or a tic it has started since.
bool FrameWorkersLimited();

// [Doruk-Aksoy] The calling thread's pool, Pool on the main thread and TicPool on the game thread, or NULL on any other thread.
JobPool *PoolHere();

// [Doruk-Aksoy] f(index, lane) for each index in [0, count) on PoolHere's threads, or in turn on a thread with no pool.
template <class F> void ParallelForHere(int count, F &f)
{
	if (JobPool *pool = PoolHere()) pool->ParallelFor(count, f);
	else for (int i = 0; i < count; i++) f(i, 0);
}

}} // namespace zx::jobs

#endif // ZX_JOBS_H
