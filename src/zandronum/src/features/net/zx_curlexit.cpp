// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] See zx_curlexit.h; the counting and the wait are computation/fetchgate_compute.h.

#include "features/net/zx_curlexit.h"

#if !defined(_WIN32)

#include "features/net/computation/fetchgate_compute.h"

#include <chrono>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace zx { namespace net {

namespace {

FetchGate g_fetches;

// [Doruk-Aksoy] Long enough for a fetch to reach its next transfer-info callback, which curl makes at least once a second.
const int kExitWaitMs = 2000;

void WaitForCurlFetches()
{
	g_fetches.Close(kExitWaitMs, [](int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); });
}

void RegisterWait(std::once_flag &once)
{
	std::call_once(once, [] { std::atexit(WaitForCurlFetches); });
}

} // namespace

bool BeginCurlFetch()
{
	// [Doruk-Aksoy] Once here too, for an exit before curl's first init where OpenSSL was initialised before it.
	static std::once_flag beforeInit;
	RegisterWait(beforeInit);
	return g_fetches.Enter();
}

void CurlInitialised()
{
	static std::once_flag afterInit;
	RegisterWait(afterInit);
}

bool CurlFetchAborted()
{
	return g_fetches.Closed();
}

void EndCurlFetch()
{
	g_fetches.Leave();
}

}} // namespace zx::net

#endif
