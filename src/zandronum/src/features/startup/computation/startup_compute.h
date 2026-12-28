// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] When a long startup step lets the startup window answer and says how far it is, and the CPU clock's rate without a wait for it.

#ifndef ZX_STARTUP_COMPUTE_H
#define ZX_STARTUP_COMPUTE_H

#include <cstdint>
#include <string>

namespace zx { namespace startup {

// [Doruk-Aksoy] How often a step lets the window answer, and how long it runs before each line about itself.
constexpr unsigned kPumpMs = 50;
constexpr unsigned kSayMs = 1000;

// [Doruk-Aksoy] The step under way and when it last let the window answer and last printed.
struct Pulse
{
	std::string work;
	unsigned pumpedMs = 0;
	unsigned saidMs = 0;
};

struct BeatDue
{
	bool pump;
	bool say;
};

// [Doruk-Aksoy] What is due at nowMs, noting it as done; another step starts its own second, and the clock may wrap.
BeatDue ComputeBeat(Pulse &pulse, const char *work, unsigned nowMs);

// [Doruk-Aksoy] The line for a step still running: "Loading textures: 1200 of 5600", or "1200 so far" while the total is unknown or passed.
std::string ComputeBeatLine(const char *work, unsigned done, unsigned total);

// [Doruk-Aksoy] How many counter ticks are missing from the 55 ms a good rate needs.
int64_t ComputeClockTicksLeft(int64_t elapsedTicks, int64_t ticksPerSecond);

// [Doruk-Aksoy] Seconds per CPU cycle, from the cycles counted over some counter ticks; 0 when nothing was counted.
double ComputeSecondsPerCycle(int64_t elapsedTicks, int64_t ticksPerSecond, int64_t cycles);

}} // namespace zx::startup

#endif // ZX_STARTUP_COMPUTE_H
