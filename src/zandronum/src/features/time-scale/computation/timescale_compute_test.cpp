// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Tests for i_timescale's clock arithmetic and the setting's range.
#include "gtest/gtest.h"
#include "features/time-scale/computation/timescale_compute.h"

#include <cmath>
#include <limits>

namespace
{
using namespace zx::timescale;

// [MGOOOOOO] A typical QueryPerformanceFrequency and clock_gettime's nanoseconds.
const timescale_count_t kQpc = 10000000ull;
const timescale_count_t kNs = 1000000000ull;

// [MGOOOOOO] At real time from the start the clock is the raw counter itself, which is what keeps every build's tics unchanged by default.
TEST(ComputeClockFromRaw, RealTimeIsTheRawCounter)
{
	const ClockAnchor start = { 0, 0, kRealTimeMilli };
	for (timescale_count_t raw : { 0ull, 1ull, 999ull, 1000ull, 123456789ull, kNs * 86400ull * 365ull })
		EXPECT_EQ(ComputeClockFromRaw(start, raw), raw);
}

// [MGOOOOOO] The clock runs at the scale from its anchor: twice as fast at 2, a tenth as fast at 0.1.
TEST(ComputeClockFromRaw, RunsAtTheScaleFromTheAnchor)
{
	const ClockAnchor fast = { 5000, 7000, 2000 };
	EXPECT_EQ(ComputeClockFromRaw(fast, 5000), 7000u);
	EXPECT_EQ(ComputeClockFromRaw(fast, 5000 + kQpc), 7000 + 2 * kQpc);
	const ClockAnchor slow = { 5000, 7000, 100 };
	EXPECT_EQ(ComputeClockFromRaw(slow, 5000 + kQpc), 7000 + kQpc / 10);
	// [MGOOOOOO] A part of a count rounds down, so the clock never reads ahead of its time.
	EXPECT_EQ(ComputeClockFromRaw(slow, 5009), 7000u);
	EXPECT_EQ(ComputeClockFromRaw(slow, 5010), 7001u);
}

// [MGOOOOOO] A count read before the anchor, as another thread can, reads as the anchor rather than wrapping.
TEST(ComputeClockFromRaw, ACountBeforeTheAnchorReadsAsTheAnchor)
{
	const ClockAnchor anchor = { 5000, 7000, 3000 };
	EXPECT_EQ(ComputeClockFromRaw(anchor, 4999), 7000u);
	EXPECT_EQ(ComputeClockFromRaw(anchor, 0), 7000u);
}

// [MGOOOOOO] The highest scale over five years of a nanosecond counter stays exact, with no 64-bit overflow.
TEST(ComputeClockFromRaw, TheHighestScaleHoldsFiveYears)
{
	const timescale_count_t fiveYears = kNs * 86400ull * 365ull * 5ull;
	const ClockAnchor anchor = { 0, 0, kMaxScaleMilli };
	EXPECT_EQ(ComputeClockFromRaw(anchor, fiveYears), fiveYears * 100ull);
	EXPECT_EQ(ComputeClockFromRaw(anchor, fiveYears + 7), fiveYears * 100ull + 700ull);
}

// [MGOOOOOO] A wait ends at the first raw count whose clock has reached the deadline, at every scale.
TEST(ComputeRawFromClock, TheFirstCountThatReachesTheDeadline)
{
	for (unsigned int scale : { kMinScaleMilli, 333u, kRealTimeMilli, 1500u, 2000u, 10000u, kMaxScaleMilli })
	{
		const ClockAnchor anchor = { 12345, 67890, scale };
		for (timescale_count_t ahead : { 1ull, 2ull, 3ull, 7ull, 999ull, 1000ull, 1001ull, kQpc / 35, kNs })
		{
			const timescale_count_t deadline = anchor.clock + ahead;
			const timescale_count_t raw = ComputeRawFromClock(anchor, deadline);
			EXPECT_GE(ComputeClockFromRaw(anchor, raw), deadline) << scale << " " << ahead;
			EXPECT_LT(ComputeClockFromRaw(anchor, raw - 1), deadline) << scale << " " << ahead;
		}
	}
}

// [MGOOOOOO] A deadline the clock already passed ends the wait at once, at the anchor.
TEST(ComputeRawFromClock, APassedDeadlineReadsAsTheAnchor)
{
	const ClockAnchor anchor = { 12345, 67890, 2000 };
	EXPECT_EQ(ComputeRawFromClock(anchor, 67890), 12345u);
	EXPECT_EQ(ComputeRawFromClock(anchor, 100), 12345u);
}

// [MGOOOOOO] A change of scale carries the clock on from where it stood, then runs it at the new scale.
TEST(ComputeRescale, CarriesTheClockOnWithoutAJump)
{
	const ClockAnchor start = { 0, 0, kRealTimeMilli };
	const ClockAnchor fast = ComputeRescale(start, 1000000, 10000);
	EXPECT_EQ(fast.raw, 1000000u);
	EXPECT_EQ(fast.clock, 1000000u);
	EXPECT_EQ(fast.scaleMilli, 10000u);
	EXPECT_EQ(ComputeClockFromRaw(fast, 1000100), 1001000u);
	const ClockAnchor back = ComputeRescale(fast, 1000100, kRealTimeMilli);
	EXPECT_EQ(back.clock, 1001000u);
	EXPECT_EQ(ComputeClockFromRaw(back, 1000200), 1001100u);
}

// [MGOOOOOO] The setting in thousandths, upstream's lowest included, rounded to the nearest.
TEST(ComputeScaleMilli, InRange)
{
	EXPECT_EQ(ComputeScaleMilli(1.f), 1000u);
	EXPECT_EQ(ComputeScaleMilli(0.05f), 50u);
	EXPECT_EQ(ComputeScaleMilli(0.3333f), 333u);
	EXPECT_EQ(ComputeScaleMilli(2.5f), 2500u);
	EXPECT_EQ(ComputeScaleMilli(20.f), 20000u);
	EXPECT_EQ(ComputeScaleMilli(100.f), 100000u);
}

// [MGOOOOOO] Below upstream's lowest, above the highest, negative or not a number, the setting is refused.
TEST(ComputeScaleMilli, OutOfRangeIsRefused)
{
	EXPECT_EQ(ComputeScaleMilli(0.f), 0u);
	EXPECT_EQ(ComputeScaleMilli(0.049f), 0u);
	EXPECT_EQ(ComputeScaleMilli(-1.f), 0u);
	EXPECT_EQ(ComputeScaleMilli(100.5f), 0u);
	EXPECT_EQ(ComputeScaleMilli(std::numeric_limits<float>::infinity()), 0u);
	EXPECT_EQ(ComputeScaleMilli(std::nanf("")), 0u);
}

// [MGOOOOOO] Offline the clock runs at the setting; in a netgame, or for a refused setting, at real time.
TEST(ComputeEffectiveScaleMilli, RealTimeInANetgame)
{
	EXPECT_EQ(ComputeEffectiveScaleMilli(10000, false), 10000u);
	EXPECT_EQ(ComputeEffectiveScaleMilli(50, false), 50u);
	EXPECT_EQ(ComputeEffectiveScaleMilli(10000, true), kRealTimeMilli);
	EXPECT_EQ(ComputeEffectiveScaleMilli(0, false), kRealTimeMilli);
}

} // namespace
