// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/jobs/jobs.h"

#include "c_cvars.h"
#include "features/mainloop/mainloop.h"

#include <cstdint>
#include <cstdio>
#include <thread>
#include "features/telemetry/telemetry.h"
#include "features/jobs/threadpriority.h"
#include "features/jobs/computation/cpumask_compute.h"
#include "features/handoff/seam.h"   // [Doruk-Aksoy] OnMainThread/OnGameThread, which pool PoolHere hands out

// [rc4l] Workers beside the main thread for a frame's parallel work: -1 picks by the machine, 0 runs everything on the main thread.
CVAR(Int, fua_jobs_threads, -1, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
EXTERN_CVAR(Bool, fua_gamethread)   // [rc4l] features/handoff: the game thread runs beside the pool's workers
// [rc4l] Microseconds an idle worker polls for the next job before it sleeps; none by default, as the poll cost ~0.4 of a core and, on a busy machine, the frame's own threads their cores, with no frame-time gain (README).
CVAR(Int, fua_jobs_spin_us, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [rc4l] Runs the frame's and the tic's threads and their workers above normal priority where the platform allows it, so other programs cannot preempt a job's slice (README).
CVAR(Bool, fua_jobs_raise_priority, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Workers beside the game thread for the reads a tic splits across threads, as the render copy's scan at its end: -1 picks by the machine, 0 runs them on the game thread alone.
CVAR(Int, fua_jobs_tic_threads, -1, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Hex masks of the logical CPUs the pools' workers and the game thread may run on, read as each starts, empty for the system's choice, to split what a tic shares with the frames beside it.
CVAR(String, fua_jobs_cpus, "", CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
CVAR(String, fua_gamethread_cpus, "", CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace jobs {

namespace {
// [rc4l] Never destroyed, so no worker is joined while the process exits.
JobPool *g_pool = NULL;
JobPool *g_ticPool = NULL;
JobPool *g_besidePool = NULL;
int g_frameLimit = -1;   // [Doruk-Aksoy] LimitFrameWorkers' count
const int kMaxWorkers = 63;
// [Doruk-Aksoy] The game thread's pool at most, since it works only at a tic's end, beside the frames' pool.
const int kTicWorkersCap = 3;

#ifdef FUA_DIAGNOSTICS
// [Doruk-Aksoy] What a pool is called in features/telemetry: its workers in traces, its lanes' runs summed, its caller's wait for the rest, and by the zone it was in that wait, its last worker's start, the workers asleep, the workers that ran and the jobs.
struct PoolNames { const char *worker, *run, *wait, *waitIn, *startIn, *asleepIn, *lanesIn, *callsIn; };
const PoolNames kNames[] = {
	{ "job", "jobs/run", "jobs/wait", "jobwait", "jobstart", "jobasleep", "joblanes", "jobcalls" },
	{ "tic job", "jobs/tic_run", "jobs/tic_wait", "ticjobwait", "ticjobstart", "ticjobasleep", "ticjoblanes", "ticjobcalls" },
	{ "beside job", "jobs/beside_run", "jobs/beside_wait", "besidejobwait", "besidejobstart", "besidejobasleep", "besidejoblanes", "besidejobcalls" },
};

// [rc4l] A pool's work in features/telemetry: each worker named in traces, every lane's runs summed, and the caller's wait for the rest.
template <int P> void WorkerStarted(int lane)
{
	char name[24];
	std::snprintf(name, sizeof(name), "%s %d", kNames[P].worker, lane);
	zx::telemetry::NameThisThread(name);
}

template <int P> void RanItems(int, int64_t start, int64_t end)
{
	const char *const name = kNames[P].run;
	static const zx::telemetry::Counter run = zx::telemetry::Register(zx::telemetry::CounterSpec{ name, "ms", zx::telemetry::CounterKind::Time, 0 });
	zx::telemetry::Region(run, start, end);
}

template <int P> void Waited(const JobWait &w)
{
	using namespace zx::telemetry;
	const char *const name = kNames[P].wait;
	static const Counter wait = Register(CounterSpec{ name, "ms", CounterKind::Time, 0 });
	Region(wait, w.start, w.end);
	if (!g_enabled) return;
	const ZoneSite *const zone = t_innermostZone;
	Region(CounterUnderZone(kNames[P].waitIn, zone), w.start, w.end);
	Region(CounterUnderZone(kNames[P].startIn, zone), w.opened, w.lastStart);
	Add(CounterUnderZone(kNames[P].asleepIn, zone, "workers", CounterKind::Total), w.asleep);
	Add(CounterUnderZone(kNames[P].lanesIn, zone, "workers", CounterKind::Total), w.lanes);
	Add(CounterUnderZone(kNames[P].callsIn, zone, "jobs", CounterKind::Total), 1);
}

const JobObserver kTelemetry[] = {
	{ zx::telemetry::NowNs, WorkerStarted<0>, RanItems<0>, Waited<0> },
	{ zx::telemetry::NowNs, WorkerStarted<1>, RanItems<1>, Waited<1> },
	{ zx::telemetry::NowNs, WorkerStarted<2>, RanItems<2>, Waited<2> },
};
const bool s_observed = (SetJobObserver(&kTelemetry[0]), true);
const JobObserver *const kTicObserver = &kTelemetry[1];
const JobObserver *const kBesideObserver = &kTelemetry[2];
#else
// [Doruk-Aksoy] A public build times no job: the pools report to no observer.
const JobObserver *const kTicObserver = nullptr;
const JobObserver *const kBesideObserver = nullptr;
#endif

// [rc4l] Each worker's thread raised as it starts, unless fua_jobs_raise_priority is off.
void WorkerThreadStart(int)
{
	if (fua_jobs_raise_priority) RaiseThisThread();
	PinThisThread(ComputeCpuMask(fua_jobs_cpus));
}

// [rc4l] The thread asking for a pool raised once, the frame's for Pool() and the game thread for TicPool(), after start-up's clock calibration has put it back to normal.
void RaiseCaller()
{
	static thread_local bool raised = false, pinned = false;
	// [Doruk-Aksoy] The game thread kept to fua_gamethread_cpus the first time it asks, as it does for TicPool() each drawn tic.
	if (!pinned && zx::handoff::OnGameThread()) PinThisThread(ComputeCpuMask(fua_gamethread_cpus));
	pinned = true;
	if (raised || !fua_jobs_raise_priority) return;
	RaiseThisThread();
	raised = true;
}

// [Doruk-Aksoy] pool made with want workers, or resized to them unless its caller may not block, its own observer set and its spin kept to fua_jobs_spin_us.
JobPool &Sized(JobPool *&pool, int want, const JobObserver *observer)
{
	RaiseCaller();
	if (want > kMaxWorkers) want = kMaxWorkers;
	if (pool == NULL)
	{
		pool = new JobPool(want, fua_jobs_spin_us, WorkerThreadStart);
		pool->SetObserver(observer);
	}
	else
	{
		want = ComputePoolWorkers(want, pool->Workers(), !zx::mainloop::Stepped());
		if (want != pool->Workers()) pool->Resize(want);
	}
	if (pool->SpinMicros() != fua_jobs_spin_us) pool->SetSpinMicros(fua_jobs_spin_us);
	return *pool;
}

// [Doruk-Aksoy] The workers of the main thread's two pools.
int FrameWorkers()
{
	const int automatic = ComputeAutoWorkers((int)std::thread::hardware_concurrency(), 7, fua_gamethread ? 2 : 1);
	return ComputeFrameWorkers(fua_jobs_threads, automatic, g_frameLimit);
}
}

void LimitFrameWorkers(int most)
{
	g_frameLimit = most;
}

bool FrameWorkersLimited()
{
	return g_frameLimit >= 0;
}

JobPool &Pool()
{
	return Sized(g_pool, FrameWorkers(), NULL);
}

JobPool &TicPool()
{
	int want = fua_jobs_tic_threads;
	if (want < 0) want = ComputeAutoWorkers((int)std::thread::hardware_concurrency(), kTicWorkersCap, 1);
	return Sized(g_ticPool, want, kTicObserver);
}

JobPool &BesidePool()
{
	return Sized(g_besidePool, FrameWorkers(), kBesideObserver);
}

JobPool *PoolHere()
{
	if (zx::handoff::OnMainThread()) return &Pool();
	if (zx::handoff::OnGameThread()) return &TicPool();
	return NULL;
}

}} // namespace zx::jobs
