// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/fly_compute.h"

#include "features/fine-chase/computation/steer_compute.h"

#include <algorithm>
#include <cstdint>

namespace zx { namespace finechase {

int64_t ComputeClimb(int64_t climb, int64_t gap, int64_t most)
{
	const int64_t wanted = std::min(std::max(gap / 8, -most), most), step = std::max<int64_t>(most / 8, 1);
	return climb + std::min(std::max(wanted - climb, -step), step);
}

int64_t ComputeClimbMost(int64_t gap, int tics, int64_t least, int64_t most)
{
	return std::min(std::max((gap < 0 ? -gap : gap) / std::max(tics, 1), least), most);
}

int ComputeClimbTics(int64_t ahead, int64_t pace)
{
	return (int)std::min<int64_t>(std::max<int64_t>(ahead / std::max<int64_t>(pace, 1) - 12, 0), kMostClimbTics);
}

int64_t ComputeFlyHeight(int64_t wanted, int64_t floor, int64_t ceiling, int64_t height, int64_t margin)
{
	return std::max(std::min(wanted, ceiling - height - margin), std::min(floor + margin, std::max(ceiling - height, floor)));
}

bool ComputeDives(int64_t distance, int64_t cruise, bool sees)
{
	return sees && cruise > 0 && distance > cruise && distance < cruise * 4;
}

bool ComputePeels(int64_t distance, int64_t cruise, bool climbsBack)
{
	return distance < (climbsBack ? cruise * 2 : cruise * 5 / 4);
}

uint32_t ComputePeelWay(int way)
{
	const uint32_t turn = (uint32_t)((way + 1) / 2) << 29;
	return (way & 1) ? turn : 0u - turn;
}

int ComputePeelPick(const int64_t (&room)[kPeelWays], int64_t enough)
{
	int best = 0;
	for (int way = 0; way < kPeelWays; way++)
	{
		if (room[way] >= enough)
			return way;
		if (room[way] > room[best])
			best = way;
	}
	return best;
}

int ComputeDiveTics(int64_t distance, int64_t pace)
{
	return (int)std::min<int64_t>(distance / std::max<int64_t>(pace, 1) + 10, kMostDiveTics);
}

Bank ComputeBank(Bank bank, int32_t turned, int32_t most, int tic)
{
	// [Doruk-Aksoy] One not seen on the tic before starts level.
	if (bank.tic != tic - 1)
		bank = Bank();
	bank.tic = tic;
	bank.before = bank.lean;
	bank.rate += (turned - bank.rate) / 8;
	const int64_t wanted = std::min(std::max((int64_t)bank.rate * most / (6 * (int32_t)kDegree), -(int64_t)most), (int64_t)most);
	bank.lean += (int32_t)std::min(std::max((wanted - bank.lean) / 8, -(int64_t)most / 10), (int64_t)most / 10);
	return bank;
}

}} // namespace zx::finechase
