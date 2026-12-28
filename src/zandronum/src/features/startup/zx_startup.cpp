// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/startup/zx_startup.h"

#include "doomtype.h"
#include "i_system.h"
#include "features/startup/computation/startup_compute.h"

#ifdef _WIN32
void I_PumpStartupWindow();
#endif

namespace {
bool g_up;
zx::startup::Pulse g_pulse;
}

namespace zx { namespace startup {

void Begin() { g_up = true; }
void End() { g_up = false; }

void Beat(const char *work, unsigned done, unsigned total)
{
	if (!g_up) return;
	const BeatDue due = ComputeBeat(g_pulse, work, I_MSTime());
	if (due.say) Printf("%s\n", ComputeBeatLine(work, done, total).c_str());
#ifdef _WIN32
	if (due.pump) I_PumpStartupWindow();
#endif
}

}} // namespace zx::startup
