// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Something the lanes of a job may each ask for: the first to ask makes it, any other waits for it, and it is kept until asked for under another stamp.

#ifndef ZX_JOBS_LANEONCE_COMPUTE_H
#define ZX_JOBS_LANEONCE_COMPUTE_H

#include <atomic>
#include <mutex>

namespace zx { namespace jobs {

class LaneOnce
{
public:
	// [Doruk-Aksoy] Runs make() unless it last ran for `stamp`, which is never 0; whether this call ran it. Every ask at once must give the same stamp.
	template <class Make> bool Ensure(unsigned stamp, Make make)
	{
		if (m_madeFor.load(std::memory_order_acquire) == stamp) return false;
		std::lock_guard<std::mutex> hold(m_making);
		if (m_madeFor.load(std::memory_order_relaxed) == stamp) return false;
		make();
		m_madeFor.store(stamp, std::memory_order_release);
		return true;
	}

private:
	std::atomic<unsigned> m_madeFor{0};
	std::mutex m_making;
};

}} // namespace zx::jobs

#endif // ZX_JOBS_LANEONCE_COMPUTE_H
