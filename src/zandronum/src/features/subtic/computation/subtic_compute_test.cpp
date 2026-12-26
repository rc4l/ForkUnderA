// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/subtic/computation/subtic_compute.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <limits>
#include <vector>

using namespace zx::subtic;

namespace {

// [Doruk-Aksoy] Runs a chain of frames of one duration, returning each frame's tics.
std::vector<int> Chain(int64_t duration, int32_t factor, int frames)
{
	std::vector<int> out;
	int carry = 0;
	for (int i = 0; i < frames; i++)
	{
		const FrameTics ft = ComputeFrameTics(duration, factor, carry);
		EXPECT_GE(ft.carry, 0);
		EXPECT_LT(ft.carry, kOne);
		out.push_back(ft.tics);
		carry = ft.carry;
	}
	return out;
}

int Sum(const std::vector<int> &v)
{
	int s = 0;
	for (int t : v)
		s += t;
	return s;
}

} // namespace

TEST(SubTic, WholeFramesAtFactorOneAreToday)
{
	for (int w = 1; w <= 40; w++)
	{
		const FrameTics ft = ComputeFrameTics(ComputeRawDuration(w, 0), kOne, 0);
		EXPECT_EQ(w, ft.tics);
		EXPECT_EQ(0, ft.carry);
	}
	EXPECT_FALSE(ComputeNeedsSubTic(0, kOne, 0));
	EXPECT_TRUE(ComputeNeedsSubTic(1, kOne, 0));
	EXPECT_TRUE(ComputeNeedsSubTic(0, kOne / 2, 0));
	EXPECT_TRUE(ComputeNeedsSubTic(0, kOne, 5));
}

TEST(SubTic, ZeroAndForeverLeaveTheCarry)
{
	FrameTics ft = ComputeFrameTics(0, kOne / 2, 1234);
	EXPECT_EQ(0, ft.tics);
	EXPECT_EQ(1234, ft.carry);
	ft = ComputeFrameTics(ComputeRawDuration(-1, 0), 3 * kOne, 999);
	EXPECT_EQ(-1, ft.tics);
	EXPECT_EQ(999, ft.carry);
}

TEST(SubTic, HalfTicFramesAlternate)
{
	const std::vector<int> tics = Chain(kOne / 2, kOne, 8);
	EXPECT_EQ((std::vector<int>{ 1, 0, 1, 0, 1, 0, 1, 0 }), tics);
}

TEST(SubTic, ScaledFramesEndOnTheFirstTicAfterTheirTime)
{
	// [Doruk-Aksoy] 2 tics at 0.75 is 1.5 tics each.
	EXPECT_EQ((std::vector<int>{ 2, 1, 2, 1 }), Chain(2 * kOne, 3 * kOne / 4, 4));
	// [Doruk-Aksoy] 1 tic at 0.625 is 0.625 tics each: 8 frames in 5 tics.
	const std::vector<int> tics = Chain(kOne, 5 * kOne / 8, 8);
	EXPECT_EQ((std::vector<int>{ 1, 1, 0, 1, 1, 0, 1, 0 }), tics);
	EXPECT_EQ(5, Sum(tics));
}

TEST(SubTic, LongChainsKeepExactTime)
{
	// [Doruk-Aksoy] 1.25-tic frames: 100 of them take 125 tics, never drifting.
	EXPECT_EQ(125, Sum(Chain(kOne + kOne / 4, kOne, 100)));
	// [Doruk-Aksoy] One-tic frames at 1.25x run 4 frames in 5 tics.
	EXPECT_EQ(125, Sum(Chain(kOne, kOne + kOne / 4, 100)));
}

TEST(SubTic, PassedThroughFramesSpendTheCarry)
{
	FrameTics ft = ComputeFrameTics(kOne / 4, kOne, kOne / 2);
	EXPECT_EQ(0, ft.tics);
	EXPECT_EQ(kOne / 4, ft.carry);
	ft = ComputeFrameTics(kOne / 4, kOne, kOne / 4);
	EXPECT_EQ(0, ft.tics);
	EXPECT_EQ(0, ft.carry);
}

TEST(SubTic, RunawayFloor)
{
	// [Doruk-Aksoy] However small, a positive frame takes 1/64 tic, so 64 run per tic.
	int carry = 0;
	int passed = 0;
	FrameTics ft = ComputeFrameTics(1, kMinFactor, carry);
	EXPECT_EQ(1, ft.tics);
	carry = ft.carry;
	EXPECT_EQ(kOne - kMinScaled, carry);
	while ((ft = ComputeFrameTics(1, kMinFactor, carry)).tics == 0)
	{
		carry = ft.carry;
		passed++;
	}
	EXPECT_EQ(63, passed);
}

TEST(SubTic, LargestDurationDoesNotOverflow)
{
	const int64_t longest = ComputeFastSlowDuration(kMaxWholeTics, kOne - 1, false, true);
	const FrameTics ft = ComputeFrameTics(longest, kMaxFactor, kOne - 1);
	EXPECT_GT(ft.tics, 2 * kMaxWholeTics * 20 - 2);
	EXPECT_GE(ft.carry, 0);
	EXPECT_LT(ft.carry, kOne);
}

TEST(SubTic, DurationFromTics)
{
	Duration d = ComputeDurationFromTics(4);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(4, d.tics);
	EXPECT_EQ(0, d.frac);

	d = ComputeDurationFromTics(0.5);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(0, d.tics);
	EXPECT_EQ(kOne / 2, d.frac);

	d = ComputeDurationFromTics(2.25);
	EXPECT_EQ(2, d.tics);
	EXPECT_EQ(kOne / 4, d.frac);

	// [Doruk-Aksoy] Rounded to the nearest 1/65536 tic.
	d = ComputeDurationFromTics(1.0 / 3.0);
	EXPECT_EQ(0, d.tics);
	EXPECT_EQ(21845, d.frac);
	d = ComputeDurationFromTics(0.9999999999);
	EXPECT_EQ(1, d.tics);
	EXPECT_EQ(0, d.frac);

	// [Doruk-Aksoy] A positive duration smaller than the unit stays positive.
	d = ComputeDurationFromTics(1e-9);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(0, d.tics);
	EXPECT_EQ(1, d.frac);

	d = ComputeDurationFromTics(0);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(0, d.tics);
	EXPECT_EQ(0, d.frac);

	d = ComputeDurationFromTics(-1);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(-1, d.tics);

	EXPECT_FALSE(ComputeDurationFromTics(-1.5).ok);
	EXPECT_FALSE(ComputeDurationFromTics(-0.5).ok);
	EXPECT_FALSE(ComputeDurationFromTics(std::numeric_limits<double>::quiet_NaN()).ok);

	d = ComputeDurationFromTics(1e9);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(kMaxWholeTics, d.tics);
	EXPECT_EQ(0, d.frac);
	d = ComputeDurationFromTics(kMaxWholeTics - 0.000001);
	EXPECT_EQ(kMaxWholeTics, d.tics);
	EXPECT_EQ(0, d.frac);
}

TEST(SubTic, DurationFromSeconds)
{
	Duration d = ComputeDurationFromSeconds(1);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(35, d.tics);
	EXPECT_EQ(0, d.frac);

	d = ComputeDurationFromSeconds(0.01);
	EXPECT_EQ(0, d.tics);
	EXPECT_EQ(22938, d.frac);

	d = ComputeDurationFromSeconds(-1);
	EXPECT_TRUE(d.ok);
	EXPECT_EQ(-1, d.tics);

	EXPECT_FALSE(ComputeDurationFromSeconds(-0.5).ok);
	EXPECT_FALSE(ComputeDurationFromSeconds(std::numeric_limits<double>::quiet_NaN()).ok);
}

TEST(SubTic, FastAndSlow)
{
	// [Doruk-Aksoy] Whole frames halve and double as today.
	EXPECT_EQ(2 * kOne, ComputeFastSlowDuration(3, 0, true, false));
	EXPECT_EQ(6 * kOne, ComputeFastSlowDuration(3, 0, false, true));
	EXPECT_EQ(3 * kOne, ComputeFastSlowDuration(3, 0, false, false));
	EXPECT_EQ(0, ComputeFastSlowDuration(0, 0, true, false));
	EXPECT_EQ(-kOne, ComputeFastSlowDuration(-1, 0, true, false));
	EXPECT_EQ(-kOne, ComputeRawDuration(-1, 0));
	// [Doruk-Aksoy] Fractional frames halve and double exactly.
	EXPECT_EQ(3 * kOne / 4, ComputeFastSlowDuration(1, kOne / 2, true, false));
	EXPECT_EQ(3 * kOne, ComputeFastSlowDuration(1, kOne / 2, false, true));
	EXPECT_EQ(kOne + kOne / 2, ComputeFastSlowDuration(1, kOne / 2, false, false));
	EXPECT_EQ(2, ComputeFastSlowDuration(0, 3, true, false));
}

TEST(SubTic, ClampFactor)
{
	EXPECT_EQ(kMinFactor, ComputeClampFactor(0));
	EXPECT_EQ(kMinFactor, ComputeClampFactor(-kOne));
	EXPECT_EQ(kMaxFactor, ComputeClampFactor((int64_t)kOne * 1000));
	EXPECT_EQ(kOne, ComputeClampFactor(kOne));
}

TEST(SubTic, FactorFromSpeed)
{
	EXPECT_EQ(kOne, ComputeFactorFromSpeed(1.0));
	EXPECT_EQ(kOne / 2, ComputeFactorFromSpeed(2.0));
	EXPECT_EQ(2 * kOne, ComputeFactorFromSpeed(0.5));
	EXPECT_EQ(52429, ComputeFactorFromSpeed(1.25));
	EXPECT_EQ(kMaxFactor, ComputeFactorFromSpeed(0.01));
	EXPECT_EQ(kMinFactor, ComputeFactorFromSpeed(100.0));
	EXPECT_EQ(kMaxFactor, ComputeFactorFromSpeed(0.0));
	EXPECT_EQ(kMaxFactor, ComputeFactorFromSpeed(-1.0));
}

TEST(SubTic, ReadyWindowFeeds)
{
	// [Doruk-Aksoy] Only a frame authored to rest that came out at 0 tics feeds the window.
	EXPECT_TRUE(ComputeFeedsReadyWindow(1, 0, 0));
	EXPECT_TRUE(ComputeFeedsReadyWindow(0, kOne / 2, 0));
	EXPECT_FALSE(ComputeFeedsReadyWindow(0, 0, 0));
	EXPECT_FALSE(ComputeFeedsReadyWindow(1, 0, 1));
	EXPECT_FALSE(ComputeFeedsReadyWindow(-1, 0, -1));
}

TEST(SubTic, RestingBits)
{
	const unsigned ready = 1, alt = 2, sw = 4;
	// [Doruk-Aksoy] A busy frame after a passed-through ready frame: the window's bits go once the checks ran.
	EXPECT_EQ(0u, ComputeRestingBits(ready | sw, ready | sw, 0, false));
	// [Doruk-Aksoy] Bits the resting frame set itself stay.
	EXPECT_EQ(sw, ComputeRestingBits(ready | sw, ready | sw, sw, false));
	EXPECT_EQ(ready | alt, ComputeRestingBits(ready | alt, ready, ready | alt, false));
	// [Doruk-Aksoy] A check that entered a new frame owns what is left.
	EXPECT_EQ(ready | sw, ComputeRestingBits(ready | sw, ready | sw, 0, true));
}

TEST(SubTic, FrameTimed)
{
	// [Doruk-Aksoy] Only a frame of no tics, no range and no fraction takes no time.
	EXPECT_FALSE(ComputeFrameTimed(0, 0, 0));
	EXPECT_TRUE(ComputeFrameTimed(1, 0, 0));
	EXPECT_TRUE(ComputeFrameTimed(-1, 0, 0));
	EXPECT_TRUE(ComputeFrameTimed(0, 3, 0));
	// [Doruk-Aksoy] A 0.75-tic frame is timed, though its whole tics are 0.
	EXPECT_TRUE(ComputeFrameTimed(0, 0, 0xC000));
}

TEST(SubTic, TimedStay)
{
	// [Doruk-Aksoy] Whole tics stay as written, a held frame held, a zero-tic frame passed through.
	EXPECT_EQ(3, ComputeTimedStay(3, 0x8000));
	EXPECT_EQ(-1, ComputeTimedStay(-1, 0));
	EXPECT_EQ(0, ComputeTimedStay(0, 0));
	// [Doruk-Aksoy] A 0.75-tic frame stays its first tic.
	EXPECT_EQ(1, ComputeTimedStay(0, 0xC000));
}

TEST(SubTic, LongestStayAndShortestLap)
{
	// [Doruk-Aksoy] Whole frames stay their tics and range, a 0.75-tic one up to a tic, a forever one never ends.
	EXPECT_EQ(5, ComputeLongestStay(3, 2, 0));
	EXPECT_EQ(1, ComputeLongestStay(0, 0, 0xC000));
	EXPECT_EQ(2, ComputeLongestStay(1, 0, 0x4000));
	EXPECT_EQ(-1, ComputeLongestStay(-1, 0, 0));
	// [Doruk-Aksoy] Two 0.75-tic frames lap in 1 or 2 whole tics, so 1 at the fewest; two whole ones in 2.
	EXPECT_EQ(1, ComputeShortestLap(2 * 0xC000));
	EXPECT_EQ(2, ComputeShortestLap(2 * kOne));
	EXPECT_EQ(0, ComputeShortestLap(2 * 0x4000));
}

TEST(SubTic, ScaledDuration)
{
	EXPECT_EQ(2 * kOne, ComputeScaledDuration(4 * kOne, kOne / 2));
	EXPECT_EQ(kMinScaled, ComputeScaledDuration(1, kMinFactor)) << "never shorter than the least";
	EXPECT_EQ(0, ComputeScaledDuration(0, kOne / 2)) << "none stays none";
	EXPECT_EQ(-kOne, ComputeScaledDuration(-kOne, kOne / 2)) << "forever stays forever";
}

TEST(SubTic, ScaledStay)
{
	// [Doruk-Aksoy] At speed 1 it is the authored stay; a forever frame and a zero-tic one keep theirs under any speed.
	EXPECT_EQ(4, ComputeScaledStay(4, 0, kOne));
	EXPECT_EQ(1, ComputeScaledStay(0, 0x8000, kOne));
	EXPECT_EQ(-1, ComputeScaledStay(-1, 0, kOne / 2));
	EXPECT_EQ(0, ComputeScaledStay(0, 0, kOne / 2));
	// [Doruk-Aksoy] Speed 2 halves 4 tics to 2 and leaves a 1-tic frame a fraction that stays 1; speed 0.5 doubles 3 to 6.
	EXPECT_EQ(2, ComputeScaledStay(4, 0, kOne / 2));
	EXPECT_EQ(1, ComputeScaledStay(1, 0, kOne / 2));
	EXPECT_EQ(6, ComputeScaledStay(3, 0, 2 * kOne));
	// [Doruk-Aksoy] The shortest scaled time still lasts.
	EXPECT_EQ(1, ComputeScaledStay(0, 1, kMinFactor));
}

TEST(SubTic, WalkStep)
{
	// [Doruk-Aksoy] A zero-tic frame passes and keeps the carry; a whole one holds from no carry.
	WalkStep s = ComputeWalkStep(0, kOne, 0x4000, false);
	EXPECT_TRUE(s.passes);
	EXPECT_EQ(0x4000, s.carry);
	EXPECT_FALSE(ComputeWalkStep(kOne, kOne, 0, false).passes);
	// [Doruk-Aksoy] At speed 2 a 1-tic frame lasts half a tic, passed by a carry of more and held by one of less.
	s = ComputeWalkStep(kOne, kOne / 2, 0xC000, false);
	EXPECT_TRUE(s.passes);
	EXPECT_EQ(0x4000, s.carry);
	EXPECT_FALSE(ComputeWalkStep(kOne, kOne / 2, 0x4000, false).passes);
	// [Doruk-Aksoy] The most a tic can carry passes one half-tic frame and holds on the next.
	s = ComputeWalkStep(0x8000, kOne, kMostCarry, false);
	ASSERT_TRUE(s.passes);
	s = ComputeWalkStep(0x8000, kOne, s.carry, false);
	EXPECT_FALSE(s.passes);
	// [Doruk-Aksoy] A forever frame and a random stay hold, the latter keeping the carry.
	EXPECT_FALSE(ComputeWalkStep(-1, kOne, kMostCarry, false).passes);
	s = ComputeWalkStep(0, kOne, 0x2000, true);
	EXPECT_FALSE(s.passes);
	EXPECT_EQ(0x2000, s.carry);
}

TEST(SubTic, EntryTicsBack)
{
	int tics[3];
	// [Doruk-Aksoy] Whole frames enter their durations apart, a held one taking none.
	const int64_t whole[3] = { 3 * kOne, 2 * kOne, -kOne };
	ComputeEntryTicsBack(whole, 3, 100, tics);
	EXPECT_EQ(95, tics[0]);
	EXPECT_EQ(98, tics[1]);
	EXPECT_EQ(100, tics[2]);
	// [Doruk-Aksoy] 0.75-tic frames enter on the first tic at or past their exact starts, 97.75, 98.5 and 99.25.
	const int64_t frac[3] = { 0xC000, 0xC000, 0xC000 };
	ComputeEntryTicsBack(frac, 3, 100, tics);
	EXPECT_EQ(98, tics[0]);
	EXPECT_EQ(99, tics[1]);
	EXPECT_EQ(100, tics[2]);
}

TEST(SubTic, PassedReport)
{
	int frames[3];
	PassedList list = {};
	EXPECT_FALSE(ComputePassedHas(list, &frames[0]));
	// [Doruk-Aksoy] Frames come in SetState's order, each with its place in the tic.
	ComputePassedAppend(list, &frames[0], 0x8000, false);
	ComputePassedAppend(list, &frames[1], 0, false);
	EXPECT_EQ(2, list.count);
	EXPECT_FALSE(list.subTic);
	EXPECT_EQ(&frames[1], list.states[1]);
	EXPECT_EQ(0x8000, list.positions[0]);
	EXPECT_TRUE(ComputePassedHas(list, &frames[1]));
	EXPECT_FALSE(ComputePassedHas(list, &frames[2]));
	EXPECT_FALSE(list.overflow);
	// [Doruk-Aksoy] A full report drops the rest and then holds any frame, as it can no longer say.
	for (int k = list.count; k < kPassedMax; ++k)
		ComputePassedAppend(list, &frames[0], 0, false);
	EXPECT_FALSE(list.overflow);
	ComputePassedAppend(list, &frames[1], 0, true);
	EXPECT_TRUE(list.overflow);
	// [Doruk-Aksoy] A sub-tic frame marks the report though it no longer fits.
	EXPECT_TRUE(list.subTic);
	EXPECT_EQ(kPassedMax, list.count);
	EXPECT_TRUE(ComputePassedHas(list, &frames[2]));
}

TEST(SubTic, AnimSetRefused)
{
	// [Doruk-Aksoy] The server and single player set anything.
	EXPECT_FALSE(ComputeAnimSetRefused(false, true, true));
	EXPECT_FALSE(ComputeAnimSetRefused(false, false, false));
	// [Doruk-Aksoy] A client sets its own actors, never the server's, nor a weapon a server actor holds.
	EXPECT_FALSE(ComputeAnimSetRefused(true, false, false));
	EXPECT_TRUE(ComputeAnimSetRefused(true, true, false));
	EXPECT_TRUE(ComputeAnimSetRefused(true, false, true));
}

TEST(SubTic, AnimTarget)
{
	// [Doruk-Aksoy] fua_SetAnimSpeed's id is its third argument, fua_GetAnimSpeed's its second; left out it is the activator by tid.
	const int set[] = { 9, 2 * kOne, 5 };
	const AnimTarget none = ComputeAnimTarget(set, 2, 2);
	EXPECT_EQ(0, none.id);
	EXPECT_FALSE(none.hasWeapon);
	const AnimTarget tid = ComputeAnimTarget(set, 3, 2);
	EXPECT_EQ(5, tid.id);
	EXPECT_FALSE(tid.hasWeapon);
	// [Doruk-Aksoy] An actor reference is passed as it is, the tid lookup resolving it.
	const int ref[] = { 9, -(1 << 30) - 7 };
	EXPECT_EQ(-(1 << 30) - 7, ComputeAnimTarget(ref, 2, 1).id);
	// [Doruk-Aksoy] A weapon class's string after the id names that weapon in the actor's inventory.
	const int weapon[] = { 9, 2 * kOne, 0, 12 };
	const AnimTarget held = ComputeAnimTarget(weapon, 4, 2);
	EXPECT_TRUE(held.hasWeapon);
	EXPECT_EQ(12, held.weapon);
	EXPECT_EQ(0, held.id);
	const int get[] = { 9, 6, 13 };
	const AnimTarget got = ComputeAnimTarget(get, 3, 1);
	EXPECT_EQ(6, got.id);
	EXPECT_EQ(13, got.weapon);
	EXPECT_EQ(24120, kSetAnimSpeed);
	EXPECT_EQ(24121, kGetAnimSpeed);
	EXPECT_EQ(24122, kSetMinAnimTics);
	EXPECT_EQ(24123, kGetMinAnimTics);
}

TEST(SubTic, FixedSpeed)
{
	// [Doruk-Aksoy] A factor back to the speed a script reads, rounded, within the factor's range.
	EXPECT_EQ(kOne, ComputeFixedSpeed(kOne));
	EXPECT_EQ(2 * kOne, ComputeFixedSpeed(kOne / 2));
	EXPECT_EQ(kOne / 2, ComputeFixedSpeed(2 * kOne));
	EXPECT_EQ(ComputeFixedSpeed(kMinFactor), ComputeFixedSpeed(1));
	// [Doruk-Aksoy] 0.05 is 3276.8 in 16.16, rounded up.
	EXPECT_EQ(3277, ComputeFixedSpeed(kMaxFactor + 5));
	EXPECT_EQ(2 * kOne, ComputeFixedSpeed(ComputeFactorFromSpeed(2.0)));
}
