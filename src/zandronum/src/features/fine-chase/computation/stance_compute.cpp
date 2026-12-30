// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/stance_compute.h"

#include <algorithm>
#include <cstdint>

#include "features/fine-chase/computation/steer_compute.h"

namespace zx { namespace finechase {

namespace {

const uint32_t kHalfTurn = 0x80000000u;

} // namespace

uint32_t ComputeTurnMost(uint32_t rate, int tics)
{
	return rate == 0 ? kHalfTurn : (uint32_t)std::min<uint64_t>((uint64_t)rate * (uint64_t)std::max(tics, 1), kHalfTurn);
}

uint8_t ComputeAimCalls(uint32_t apart, uint32_t turn)
{
	return (uint8_t)std::min<uint32_t>(apart / std::max<uint32_t>(turn, 1) + 2, 255);
}

bool ComputeBacks(bool backing, bool timeOver, int64_t distance, int64_t keep)
{
	if (keep <= 0)
		return false;
	return distance < keep || (backing && !timeOver && distance < keep + keep / 2);
}

Leg ComputeLeg(int roll, int lastSide)
{
	if (lastSide != 0 && (roll & 3) == 0)
		return Leg{ 0, 12 + (roll >> 2 & 15) };
	const int side = lastSide == 0 ? ((roll & 1) ? 1 : -1) : (roll & 3) == 1 ? lastSide : -lastSide;
	return Leg{ side, 26 + (roll >> 2 & 63) };
}

int32_t ComputeStrafe(int side, int64_t distance, int64_t keep, int64_t reach)
{
	const int64_t widest = (keep > 0 ? 90 : 55) * (int64_t)kDegree, narrowest = 35 * (int64_t)kDegree;
	const int64_t past = std::min(std::max<int64_t>(distance - keep, 0), reach);
	return (int32_t)((widest - (widest - narrowest) * past / reach) * side);
}

int32_t ComputeBackTry(int side, int k)
{
	static const int kFromBack[kBackTries] = { 25, 0, -40, 70, -75 };
	const int lean = k == 0 && side == 0 ? 0 : kFromBack[k] * (side < 0 ? -1 : 1);
	return (int32_t)(kHalfTurn + (uint32_t)(lean * (int32_t)kDegree));
}

bool ComputeTimeOver(int until, int now, int longest)
{
	return now >= until || until - now > longest;
}

}} // namespace zx::finechase
