// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/time-scale/computation/timescale_compute.h"

#include <cmath>

namespace zx { namespace timescale {

namespace {

// [MGOOOOOO] floor( count * mul / div ) split as i_tictime's TIC_ScaleRawWith is, so the product stays inside 64 bits.
timescale_count_t ScaleFloor(timescale_count_t count, timescale_count_t mul, timescale_count_t div)
{
	return (count / div) * mul + ((count % div) * mul) / div;
}

// [MGOOOOOO] The same scale rounded up.
timescale_count_t ScaleCeil(timescale_count_t count, timescale_count_t mul, timescale_count_t div)
{
	return (count / div) * mul + ((count % div) * mul + div - 1) / div;
}

} // namespace

timescale_count_t ComputeClockFromRaw(const ClockAnchor &anchor, timescale_count_t raw)
{
	if (raw <= anchor.raw)
		return anchor.clock;
	return anchor.clock + ScaleFloor(raw - anchor.raw, anchor.scaleMilli, kRealTimeMilli);
}

timescale_count_t ComputeRawFromClock(const ClockAnchor &anchor, timescale_count_t clock)
{
	if (clock <= anchor.clock)
		return anchor.raw;
	return anchor.raw + ScaleCeil(clock - anchor.clock, kRealTimeMilli, anchor.scaleMilli);
}

ClockAnchor ComputeRescale(const ClockAnchor &anchor, timescale_count_t raw, unsigned int scaleMilli)
{
	const ClockAnchor next = { raw, ComputeClockFromRaw(anchor, raw), scaleMilli };
	return next;
}

unsigned int ComputeScaleMilli(float value)
{
	// [MGOOOOOO] A NaN fails both comparisons, so it is refused with the values out of range.
	if (!(value >= kMinScaleMilli / 1000.f && value <= kMaxScaleMilli / 1000.f))
		return 0;
	return (unsigned int)std::lround(value * 1000.0);
}

unsigned int ComputeEffectiveScaleMilli(unsigned int settingMilli, bool netgame)
{
	if (netgame || settingMilli == 0)
		return kRealTimeMilli;
	return settingMilli;
}

}} // namespace zx::timescale
