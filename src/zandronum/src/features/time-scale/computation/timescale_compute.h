// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] i_timescale's arithmetic: the tic clock as the raw counter run at a scale, carried on
// from where it stood when the scale last changed, and the raw count a wait for it ends at.

#ifndef ZX_TIMESCALE_COMPUTE_H
#define ZX_TIMESCALE_COMPUTE_H

typedef unsigned long long timescale_count_t;

namespace zx { namespace timescale {

// [MGOOOOOO] Real time, in the thousandths every scale here is counted in.
const unsigned int kRealTimeMilli = 1000;

// [MGOOOOOO] Upstream's lowest scale, 0.05, and a highest of 100 that keeps a nanosecond clock inside 64 bits for five years.
const unsigned int kMinScaleMilli = 50;
const unsigned int kMaxScaleMilli = 100000;

// [MGOOOOOO] Where the clock stood when the scale last changed, and the scale since.
struct ClockAnchor
{
	timescale_count_t raw;		// the raw count at the change
	timescale_count_t clock;	// the clock's count at the change
	unsigned int scaleMilli;	// thousandths of real time since
};

// [MGOOOOOO] The clock at a raw count; a count from before the anchor reads as the anchor.
timescale_count_t ComputeClockFromRaw(const ClockAnchor &anchor, timescale_count_t raw);

// [MGOOOOOO] The first raw count at which the clock reads at least `clock`; one already passed reads as the anchor.
timescale_count_t ComputeRawFromClock(const ClockAnchor &anchor, timescale_count_t clock);

// [MGOOOOOO] The anchor for a new scale taken at a raw count, so the clock carries on without a jump.
ClockAnchor ComputeRescale(const ClockAnchor &anchor, timescale_count_t raw, unsigned int scaleMilli);

// [MGOOOOOO] A setting's value in thousandths, or 0 for one out of range or not a number.
unsigned int ComputeScaleMilli(float value);

// [MGOOOOOO] The scale the clock runs at: real time in a netgame, whose server keeps every tic.
unsigned int ComputeEffectiveScaleMilli(unsigned int settingMilli, bool netgame);

}} // namespace zx::timescale

#endif // ZX_TIMESCALE_COMPUTE_H
