// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/frame/framestall.h"
#include "features/frame/computation/framestall_compute.h"
#include "features/gamecopy/gamecopy.h"
#include "features/jobs/jobs.h"   // [Doruk-Aksoy] FrameWorkersLimited

#include "c_cvars.h"

#include <chrono>

// [rc4l] Microseconds burned on every frame once its tics have run, as a heavy view's frame costs (debug).
CVAR(Int, fua_debug_framestall_us, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [rc4l] Microseconds burned inside each tic's playsim, on whichever thread runs it, as a heavy fight's tic costs (debug).
CVAR(Int, fua_debug_playsim_us, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Microseconds more in each tic's playsim unless the frame's pools are kept to fewer workers, as their memory traffic costs on some processors (debug).
CVAR(Int, fua_debug_playsim_workers_us, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Microseconds burned in each render copy fill, as a DnD client's mirror pass costs (debug).
CVAR(Int, fua_debug_fill_us, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace frame {

namespace {

// [rc4l] Spin on this thread for the stall a debug cvar asks for.
void Burn(int askedUs)
{
	const int us = ComputeStallUs(askedUs);
	if (us <= 0) return;
	const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(us);
	while (std::chrono::steady_clock::now() < until) {}
}

} // namespace

void DebugFrameStall() { Burn(fua_debug_framestall_us); }

void DebugPlaysimStall() { Burn(fua_debug_playsim_us + (zx::jobs::FrameWorkersLimited() ? 0 : fua_debug_playsim_workers_us)); }

namespace {

void DebugFillStall() { Burn(fua_debug_fill_us); }

} // namespace

}} // namespace zx::frame

// [Doruk-Aksoy] Each render copy fill burns fua_debug_fill_us.
static const bool g_bFillStallInstalled = (zx::gamecopy::SetFillStall(&zx::frame::DebugFillStall), true);
