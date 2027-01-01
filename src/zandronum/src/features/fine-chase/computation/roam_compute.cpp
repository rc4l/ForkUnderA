// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/roam_compute.h"

#include "features/fine-chase/computation/steer_compute.h"

#include <algorithm>
#include <cstdint>

namespace zx { namespace finechase {

namespace {

// [Doruk-Aksoy] Neighbouring seeds land far apart.
uint32_t Mixed(uint32_t seed)
{
	seed = (seed ^ seed >> 16) * 0x45d9f3bu;
	seed = (seed ^ seed >> 16) * 0x45d9f3bu;
	return seed ^ seed >> 16;
}

// [Doruk-Aksoy] It leans fully from this many map units on, and not at all within the other.
const int64_t kLeanFar = 768, kLeanNear = 160;

} // namespace

int ComputeOwnShare(int least, int most, uint32_t seed)
{
	least = std::min(std::max(least, 0), 100);
	most = std::min(std::max(most, least), 100);
	return least + (int)(Mixed(seed) % (uint32_t)(most - least + 1));
}

AstrayCost ComputeAstrayCost(int error)
{
	return AstrayCost{ 20 + error * 2 / 5, 45 + error * 5 / 2 };
}

bool ComputeStrays(int error, int roll, int here, int mark, int lastCost)
{
	return roll < error && here + lastCost <= mark;
}

int ComputeRoughReach(int error, int here)
{
	return std::min(error * 6 / 5, here / 2);
}

int ComputePauseTics(int error, int least, int most, int roll)
{
	if (least < 0)
	{
		least = 12 + error / 5;
		most = least + 15;
	}
	return least + roll % (std::max(most - least, 0) + 1);
}

int32_t ComputeLookRound(int gone, int tics, int side)
{
	return (gone * 2 < tics ? side : -side) * 60 * (int32_t)kDegree;
}

int ComputeFlankMore(int here)
{
	return std::min(std::max(here / 4, 15), 150);
}

int32_t ComputeLean(uint32_t seed, int64_t distance)
{
	const uint32_t mixed = Mixed(seed);
	const int64_t most = (12 + (int64_t)(mixed >> 1) % 24) * kDegree;
	const int64_t share = std::min(std::max<int64_t>(distance - kLeanNear, 0), kLeanFar - kLeanNear);
	return (int32_t)((mixed & 1 ? most : -most) * share / (kLeanFar - kLeanNear));
}

int ComputeTripTics(int cells, int64_t stride, int tics)
{
	// [Doruk-Aksoy] Twice what a cell's diagonal a step takes, and two seconds.
	return 70 + (int)std::min<int64_t>((int64_t)cells * 45 * 16 * 2 * tics / std::max<int64_t>(stride, 1), 35 * 120);
}

}} // namespace zx::finechase
