// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The fetches running on worker threads and the exit's wait for them, so an exit never cleans OpenSSL up under one (zx_curlexit.cpp).

#ifndef ZX_FETCHGATE_COMPUTE_H
#define ZX_FETCHGATE_COMPUTE_H

#include <atomic>

namespace zx { namespace net {

class FetchGate
{
public:
	// [Doruk-Aksoy] constexpr, so a test taking it by reference needs no definition out of the class, which clang's linker would want.
	static constexpr int kPollMs = 10;

	// [Doruk-Aksoy] Whether a fetch may start, then counted as running until Leave; false once the gate is closed.
	bool Enter();
	void Leave();
	bool Closed() const { return m_closed.load(); }
	// [Doruk-Aksoy] Closes the gate and waits for the running fetches, sleep(kPollMs) between looks for up to timeoutMs; whether none is left.
	template <class Sleep>
	bool Close(int timeoutMs, Sleep &&sleep)
	{
		m_closed.store(true);
		for (int waited = 0; m_active.load() > 0; waited += kPollMs)
		{
			if (waited >= timeoutMs) return false;
			sleep(kPollMs);
		}
		return true;
	}

private:
	std::atomic<int> m_active{ 0 };
	std::atomic<bool> m_closed{ false };
};

}} // namespace zx::net

#endif // ZX_FETCHGATE_COMPUTE_H
