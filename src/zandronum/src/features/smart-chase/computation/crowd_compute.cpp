// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/crowd_compute.h"

#include <algorithm>
#include <cstdlib>

namespace zx { namespace smartchase {

bool ComputeStaysNear(Anchor &anchor, int64_t x, int64_t y, int tic)
{
	// [Doruk-Aksoy] Longer than this between two calls it was doing something else, such as attacking.
	const int most = 8;
	if (anchor.tic >= 0 && std::max(std::abs(x - anchor.x), std::abs(y - anchor.y)) < kCell)
	{
		anchor.stuck += std::min(tic - anchor.tic, most);
		anchor.tic = tic;
		return true;
	}
	anchor.x = x;
	anchor.y = y;
	anchor.tic = tic;
	anchor.stuck = 0;
	return false;
}

bool ComputeStillWaits(const Sight &was, const Sight &now, int tic, int until)
{
	return tic < until && was.x == now.x && was.y == now.y && was.ahead == now.ahead && was.target == now.target && now.health >= was.health &&
		(now.dirs & ~was.dirs) == 0 && !now.close;
}

bool ComputeBeside(int64_t dx, int64_t dy, int64_t radii, int64_t gap)
{
	return std::max(std::abs(dx), std::abs(dy)) < radii + gap;
}

uint64_t ComputeSeen(uint64_t seen, int64_t x, int64_t y)
{
	return ((seen ^ (uint64_t)x) * 0x9E3779B97F4A7C15ull ^ (uint64_t)y) * 0x9E3779B97F4A7C15ull;
}

bool ComputeGoesFirst(const Claim &mine, const Claim &other)
{
	return mine.here != other.here ? mine.here < other.here : mine.off != other.off ? mine.off < other.off : mine.number < other.number;
}

// [Doruk-Aksoy] How far off the middle of a place both ways along an axis are as good, some one step.
static const int64_t kNearMiddle = 8 * kUnit;

Shift ComputeShift(int64_t dx, int64_t dy, int64_t radii, unsigned open)
{
	Shift shift;
	for (int d = 0; d < 8; d += 2)
	{
		const int64_t far = radii - (dx * kDirX[d] + dy * kDirY[d]);
		// [Doruk-Aksoy] A way through the place itself would be left again for the short one at the next step.
		if (!(open >> d & 1) || far <= 0 || far > radii + kNearMiddle)
			continue;
		int k = shift.count++;
		for (; k > 0 && shift.far[k - 1] > far; k--)
		{
			shift.far[k] = shift.far[k - 1];
			shift.dirs[k] = shift.dirs[k - 1];
		}
		shift.far[k] = far;
		shift.dirs[k] = (uint8_t)d;
	}
	return shift;
}

int64_t ComputeRoomTo(int dir, int64_t dx, int64_t dy, int64_t radii)
{
	return std::max<int64_t>(0, dx * kDirX[dir] + dy * kDirY[dir] - radii);
}

}} // namespace zx::smartchase
