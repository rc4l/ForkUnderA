// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/startup/computation/startup_compute.h"

namespace zx { namespace startup {

BeatDue ComputeBeat(Pulse &pulse, const char *work, unsigned nowMs)
{
	if (pulse.work != work)
	{
		pulse.work = work;
		pulse.saidMs = nowMs;
	}
	const BeatDue due = { nowMs - pulse.pumpedMs >= kPumpMs, nowMs - pulse.saidMs >= kSayMs };
	if (due.pump) pulse.pumpedMs = nowMs;
	if (due.say) pulse.saidMs = nowMs;
	return due;
}

std::string ComputeBeatLine(const char *work, unsigned done, unsigned total)
{
	const std::string line = std::string(work) + ": " + std::to_string(done);
	return done < total ? line + " of " + std::to_string(total) : line + " so far";
}

int64_t ComputeClockTicksLeft(int64_t elapsedTicks, int64_t ticksPerSecond)
{
	const int64_t wanted = ticksPerSecond * 11 / 200;
	return elapsedTicks < wanted ? wanted - elapsedTicks : 0;
}

double ComputeSecondsPerCycle(int64_t elapsedTicks, int64_t ticksPerSecond, int64_t cycles)
{
	if (cycles <= 0 || ticksPerSecond <= 0) return 0;
	return double(elapsedTicks) / (double(cycles) * double(ticksPerSecond));
}

}} // namespace zx::startup
