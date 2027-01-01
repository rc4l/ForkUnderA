// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/jobs/computation/jobpool_compute.h"

#include <chrono>

namespace zx { namespace jobs {

int ComputeChunkCount(int count, int chunk)
{
	if (count <= 0) return 0;
	if (chunk <= 0) return 1;
	return (count + chunk - 1) / chunk;
}

void ComputeChunkBounds(int count, int chunk, int index, int &lo, int &hi)
{
	if (chunk <= 0) { lo = 0; hi = count > 0 ? count : 0; return; }
	lo = index * chunk;
	hi = lo + chunk < count ? lo + chunk : count;
	if (lo > hi) lo = hi;
}

int ComputeChunkFor(int count, int chunk, int workers)
{
	if (workers > 0) return chunk;
	return count > 0 ? count : 1;
}

namespace {

std::atomic<const JobObserver *> g_observer{ nullptr };

} // namespace

void SetJobObserver(const JobObserver *observer)
{
	g_observer.store(observer, std::memory_order_release);
}

JobPool::JobPool(int workers, int spinMicros, ThreadStartFn threadStart)
	: m_spinMicros(spinMicros), m_fn(NULL), m_user(NULL), m_count(0), m_next(0), m_done(0), m_open(false),
	  m_generation(0), m_active(0), m_sleeping(0), m_stop(false), m_observer(nullptr), m_threadStart(threadStart)
{
	Resize(workers);
}

JobPool::~JobPool()
{
	Stop();
}

const JobObserver *JobPool::Observer() const
{
	const JobObserver *own = m_observer.load(std::memory_order_acquire);
	return own != nullptr ? own : g_observer.load(std::memory_order_acquire);
}

void JobPool::Stop()
{
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_stop.store(true);
	}
	m_wake.notify_all();
	for (size_t i = 0; i < m_threads.size(); i++) m_threads[i].join();
	m_threads.clear();
	m_stop.store(false);
}

void JobPool::Resize(int workers)
{
	Stop();
	m_laneStart.assign(workers > 0 ? workers : 0, -1);
	// [Doruk-Aksoy] Each told the generation it starts at, so a job opened before its thread runs is not one it takes for seen.
	for (int i = 0; i < workers; i++) m_threads.push_back(std::thread(&JobPool::WorkerMain, this, i + 1, m_generation.load()));
}

bool JobPool::SpinFor(unsigned seen)
{
	const std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now() + std::chrono::microseconds(m_spinMicros.load());
	for (int spins = 0; ; spins++)
	{
		if (m_generation.load() != seen || m_stop.load()) return true;
		// [rc4l] The clock is read every 64 polls, so a short spin still polls 64 times.
		if ((spins & 63) == 63 && std::chrono::steady_clock::now() >= until) return false;
		std::this_thread::yield();
	}
}

void JobPool::Sleep(unsigned seen)
{
	std::unique_lock<std::mutex> lock(m_mutex);
	m_sleeping.fetch_add(1);
	m_wake.wait(lock, [this, seen] { return m_generation.load() != seen || m_stop.load(); });
	m_sleeping.fetch_sub(1);
}

void JobPool::WorkerMain(int lane, unsigned seen)
{
	if (m_threadStart != NULL) m_threadStart(lane);
	bool announced = false;
	for (;;)
	{
		if (!SpinFor(seen)) Sleep(seen);
		if (m_stop.load()) return;
		const unsigned g = m_generation.load();
		seen = g;
		// [rc4l] Joining before looking at the job lets the caller wait for every worker that may still touch it; one that joins after the job closed leaves at once.
		m_active.fetch_add(1);
		const JobObserver *o = Observer();
		if (o != nullptr && !announced) { o->workerStarted(lane); announced = true; }
		if (m_open.load() && m_generation.load() == g) RunItems(lane);
		m_active.fetch_sub(1);
	}
}

void JobPool::RunItems(int lane)
{
	const JobObserver *o = Observer();
	const int64_t start = o != nullptr ? o->now() : 0;
	int ran = 0;
	for (int i = m_next.fetch_add(1); i < m_count; i = m_next.fetch_add(1))
	{
		m_fn(m_user, i, lane);
		m_done.fetch_add(1);
		ran++;
	}
	if (o != nullptr && ran > 0) o->ranItems(lane, start, o->now());
	if (lane > 0 && ran > 0) m_laneStart[lane - 1] = start;
}

void JobPool::ParallelFor(int count, IndexFn fn, void *user)
{
	// [Doruk-Aksoy] One index is the caller's own at once.
	if (count == 1) { fn(user, 0, 0); return; }
	Begin(count, fn, user);
	Finish();
}

void JobPool::Begin(int count, IndexFn fn, void *user)
{
	m_begun = true;
	m_fn = fn;
	m_user = user;
	m_count = count;
	m_inline = m_threads.empty() || count <= 0;
	if (m_inline) return;
	const JobObserver *o = Observer();
	m_opened = o != nullptr ? o->now() : 0;
	m_next.store(0);
	m_done.store(0);
	for (int64_t &start : m_laneStart) start = -1;
	m_open.store(true);
	m_generation.fetch_add(1);
	// [rc4l] Taking the lock orders the new generation before a sleeper's check of it, so no wake is lost.
	m_asleep = m_sleeping.load();
	if (m_asleep > 0) { std::lock_guard<std::mutex> lock(m_mutex); }
	m_wake.notify_all();
}

void JobPool::Finish()
{
	if (!m_begun) return;
	m_begun = false;
	const int count = m_count;
	if (m_inline)
	{
		for (int i = 0; i < count; i++) m_fn(m_user, i, 0);
		return;
	}
	const JobObserver *o = Observer();
	RunItems(0);
	const int64_t waitStart = o != nullptr ? o->now() : 0;
	while (m_done.load() < count) std::this_thread::yield();
	m_open.store(false);
	while (m_active.load() != 0) std::this_thread::yield();
	if (o == nullptr) return;
	JobWait wait = { m_opened, waitStart, o->now(), m_asleep, 0, m_opened };
	ComputeLaneStarts(m_laneStart.data(), (int)m_laneStart.size(), wait.lanes, wait.lastStart);
	o->waited(wait);
}

void JobPool::Wake()
{
	if (m_sleeping.load() == 0) return;
	// [Doruk-Aksoy] A new generation with no job open, which a woken worker joins and leaves at once, as one that comes after a job closed.
	m_generation.fetch_add(1);
	{ std::lock_guard<std::mutex> lock(m_mutex); }
	m_wake.notify_all();
}

void ComputeLaneStarts(const int64_t *starts, int workers, int &ran, int64_t &last)
{
	for (int i = 0; i < workers; i++)
	{
		if (starts[i] < 0) continue;
		ran++;
		if (starts[i] > last) last = starts[i];
	}
}

int ComputeAutoWorkers(int hardwareThreads, int cap, int reserved)
{
	const int workers = hardwareThreads / 2 - reserved;
	if (workers <= 0) return 0;
	return workers < cap ? workers : cap;
}

int ComputePoolWorkers(int want, int have, bool mayBlock)
{
	return mayBlock ? want : have;
}

}} // namespace zx::jobs
