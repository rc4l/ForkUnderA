// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/subtic/computation/subtic_compute.h"

#include <cmath>

namespace zx { namespace subtic {

int64_t ComputeRawDuration(int wholeTics, int frac)
{
	if (wholeTics < 0)
		return -kOne;
	return (int64_t)wholeTics * kOne + frac;
}

int64_t ComputeScaledDuration(int64_t duration, int32_t factor)
{
	if (duration <= 0)
		return duration;
	const int64_t scaled = (duration * factor) >> 16;
	return (scaled < kMinScaled) ? kMinScaled : scaled;
}

FrameTics ComputeFrameTics(int64_t duration, int32_t factor, int carry)
{
	FrameTics out = { 0, carry };
	if (duration < 0)
	{
		out.tics = -1;
		return out;
	}
	if (duration == 0)
		return out;

	const int64_t scaled = ComputeScaledDuration(duration, factor);
	const int64_t rem = scaled - carry;
	if (rem <= 0)
	{
		out.carry = (int)(carry - scaled);
		return out;
	}
	const int64_t tics = (rem + kOne - 1) / kOne;
	out.tics = (int)tics;
	out.carry = (int)(tics * kOne - rem);
	return out;
}

bool ComputeNeedsSubTic(int frac, int32_t factor, int carry)
{
	return frac != 0 || factor != kOne || carry != 0;
}

Duration ComputeDurationFromTics(double tics)
{
	Duration out = { 0, 0, false };
	if (std::isnan(tics))
		return out;
	if (tics == -1.0)
	{
		out.tics = -1;
		out.ok = true;
		return out;
	}
	if (tics < 0)
		return out;

	out.ok = true;
	if (tics >= kMaxWholeTics)
	{
		out.tics = kMaxWholeTics;
		return out;
	}
	int64_t raw = (int64_t)std::floor(tics * kOne + 0.5);
	// [Doruk-Aksoy] A positive duration never rounds to a 0-tic frame, so it keeps its runaway guard.
	if (raw == 0 && tics > 0)
		raw = 1;
	// [Doruk-Aksoy] Under kMaxWholeTics, rounding reaches kMaxWholeTics whole tics at most, so raw needs no clamp.
	out.tics = (int)(raw / kOne);
	out.frac = (int)(raw % kOne);
	return out;
}

Duration ComputeDurationFromSeconds(double seconds)
{
	if (seconds == -1.0)
		return ComputeDurationFromTics(-1.0);
	if (!(seconds >= 0))
		return Duration{ 0, 0, false };
	return ComputeDurationFromTics(seconds * 35.0);
}

int64_t ComputeFastSlowDuration(int wholeTics, int frac, bool fast, bool slow)
{
	if (wholeTics < 0)
		return -kOne;
	if (frac == 0)
	{
		if (fast)
			return (int64_t)(wholeTics - (wholeTics >> 1)) * kOne;
		if (slow)
			return (int64_t)(wholeTics << 1) * kOne;
		return (int64_t)wholeTics * kOne;
	}
	const int64_t raw = ComputeRawDuration(wholeTics, frac);
	if (fast)
		return raw - (raw >> 1);
	if (slow)
		return raw * 2;
	return raw;
}

int32_t ComputeClampFactor(int64_t factor)
{
	if (factor < kMinFactor)
		return kMinFactor;
	if (factor > kMaxFactor)
		return kMaxFactor;
	return (int32_t)factor;
}

int32_t ComputeFactorFromSpeed(double speed)
{
	if (!(speed > 0))
		return kMaxFactor;
	return ComputeClampFactor((int64_t)std::floor(kOne / speed + 0.5));
}

bool ComputeFeedsReadyWindow(int authoredTics, int authoredFrac, int computedTics)
{
	return computedTics == 0 && (authoredTics > 0 || authoredFrac > 0);
}

unsigned ComputeRestingBits(unsigned afterChecks, unsigned tickBits, unsigned ownBits, bool weaponSetDuringChecks)
{
	if (weaponSetDuringChecks)
		return afterChecks;
	return afterChecks & ~(tickBits & ~ownBits);
}

AnimTarget ComputeAnimTarget(const int *args, int argCount, int idArg)
{
	const int id = argCount > idArg ? args[idArg] : 0;
	const bool hasWeapon = argCount > idArg + 1;
	return AnimTarget{ id, hasWeapon, hasWeapon ? args[idArg + 1] : 0 };
}

int ComputeScaledStay(int tics, int ticFrac, int32_t factor)
{
	if ((factor == kOne) || (tics < 0))
		return ComputeTimedStay(tics, ticFrac);
	const int64_t scaled = ComputeScaledDuration(ComputeRawDuration(tics, ticFrac), factor);
	return ComputeTimedStay((int)(scaled >> 16), (int)(scaled & 0xFFFF));
}

WalkStep ComputeWalkStep(int64_t duration, int32_t factor, int carry, bool ranged)
{
	WalkStep out = { false, carry };
	if (ranged)
		return out;
	const FrameTics ft = ComputeFrameTics(duration, factor, carry);
	out.passes = (ft.tics == 0);
	out.carry = ft.carry;
	return out;
}

void ComputeEntryTicsBack(const int64_t *durations, int count, int endTic, int *outTics)
{
	int64_t at = (int64_t)endTic * kOne;
	for (int k = count; k-- > 0; )
	{
		at -= (durations[k] > 0) ? durations[k] : 0;
		outTics[k] = (int)((at + kOne - 1) >> 16);
	}
}

void ComputePassedAppend(PassedList &list, const void *state, int32_t position, bool subTic)
{
	list.subTic = list.subTic || subTic;
	if (list.count >= kPassedMax)
	{
		list.overflow = true;
		return;
	}
	list.states[list.count] = state;
	list.positions[list.count] = position;
	++list.count;
}

bool ComputePassedHas(const PassedList &list, const void *state)
{
	if (list.overflow)
		return true;
	for (int k = 0; k < list.count; ++k)
	{
		if (list.states[k] == state)
			return true;
	}
	return false;
}

bool ComputeAnimSetRefused(bool isClient, bool serverSent, bool ownerServerSent)
{
	return isClient && (serverSent || ownerServerSent);
}

int32_t ComputeFixedSpeed(int32_t factor)
{
	const int64_t f = ComputeClampFactor(factor);
	return (int32_t)(((int64_t)kOne * kOne + f / 2) / f);
}

}} // namespace zx::subtic
