// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/steer_compute.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace zx { namespace finechase {

uint32_t ComputeApart(uint32_t a, uint32_t b)
{
	const uint32_t d = a - b;
	return d > 0x80000000u ? 0u - d : d;
}

int64_t ComputeAway(int64_t dx, int64_t dy)
{
	return (int64_t)std::sqrt((double)dx * (double)dx + (double)dy * (double)dy);
}

uint32_t ComputeTurned(uint32_t facing, uint32_t wanted, uint32_t most)
{
	if (ComputeApart(facing, wanted) <= most)
		return wanted;
	return wanted - facing < 0x80000000u ? facing + most : facing - most;
}

int ComputeStride(uint32_t apart, int least)
{
	const uint32_t all = 45 * kDegree, none = 120 * kDegree;
	if (apart <= all)
		return 256;
	return apart >= none ? least : std::max(least, (int)((uint64_t)(none - apart) * 256 / (none - all)));
}

int ComputeStrideNear(uint32_t apart, uint32_t turn, int64_t distance, int64_t stride, int least)
{
	const int whole = ComputeStride(apart, least);
	// [Doruk-Aksoy] Steps left to the point against steps the turn still takes.
	if (apart <= turn || turn == 0 || distance >= stride * (int64_t)(apart / turn + 1))
		return whole;
	return std::min(whole, (int)(std::max<int64_t>(distance, 0) * 256 / (stride * (int64_t)(apart / turn + 1))));
}

namespace {

// [Doruk-Aksoy] A smooth wave of 65536 a period between -32768 and 32768, two parabolas for a sine.
int32_t Wave(uint32_t phase)
{
	const int64_t p = (int64_t)(phase & 0xffffu) - 32768;
	return (int32_t)(4 * p * (32768 - std::abs(p)) / 32768);
}

} // namespace

int32_t ComputeSway(uint32_t seed, int tic, int32_t most)
{
	const uint32_t mixed = seed * 2654435761u;
	const uint32_t slow = 140 + (mixed >> 25), quick = 60 + (mixed >> 11 & 31);
	const int64_t a = Wave((uint32_t)((uint64_t)(uint32_t)tic * 65536 / slow) + (mixed & 0xffffu));
	const int64_t b = Wave((uint32_t)((uint64_t)(uint32_t)tic * 65536 / quick) + (mixed >> 16));
	return (int32_t)((2 * a + b) * most / (3 * 32768));
}

int32_t ComputeSwayMost(int32_t most, int64_t distance, int64_t reach)
{
	return distance >= reach ? most : distance <= 0 ? 0 : (int32_t)(most * distance / reach);
}

int32_t ComputeDetour(int side, int k)
{
	static const int kOffsets[kDetours] = { 25, 50, 80, -30, -60, 110, -95, 150 };
	return (side < 0 ? -1 : 1) * kOffsets[k] * (int32_t)kDegree;
}

Slides ComputeSlides(int64_t dx, int64_t dy, int64_t stride)
{
	Slides slides = {};
	const bool xFirst = std::abs(dx) >= std::abs(dy);
	for (int k = 0; k < 2; k++)
	{
		const bool alongX = (k == 0) == xFirst;
		const int64_t step = std::min(std::max(alongX ? dx : dy, -stride), stride);
		if (std::abs(step) < 16)
			continue;
		slides.x[slides.count] = alongX ? step : 0;
		slides.y[slides.count++] = alongX ? 0 : step;
	}
	return slides;
}

bool ComputeLooksRound(int stuck, int roll)
{
	return stuck <= 2 || (roll & 3) == 0;
}

bool ComputeTries(int32_t detour, bool amongOthers, int roll)
{
	return !amongOthers || std::abs((int64_t)detour) <= 90 * (int64_t)kDegree || (roll & 7) == 0;
}

int ComputeJamCalls(int stuck, bool amongOthers, int roll)
{
	return amongOthers && stuck >= 3 ? 16 + (roll & 15) : 0;
}

bool ComputePicksSide(int side, int freeCalls)
{
	return side == 0 || freeCalls >= 8;
}

int32_t ComputeEased(int32_t detour)
{
	return std::abs((int64_t)detour) < 10 * (int64_t)kDegree ? 0 : detour / 2;
}

}} // namespace zx::finechase
