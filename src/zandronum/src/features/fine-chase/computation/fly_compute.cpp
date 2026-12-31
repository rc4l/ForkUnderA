// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/fly_compute.h"

#include "features/fine-chase/computation/steer_compute.h"

#include <algorithm>
#include <cmath>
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

int32_t ComputeSpin(int32_t spin, int32_t apart, int32_t most, int tics)
{
	const double off = std::abs((double)apart), gather = most / 16.0;
	const int32_t wanted = (int32_t)std::min({ (double)most, std::sqrt(gather * off), off / tics });
	const int32_t step = (int32_t)(gather * tics);
	const int32_t next = std::min(std::max(apart < 0 ? -wanted : wanted, spin - step), spin + step);
	// [Doruk-Aksoy] Never past where it turns to.
	return (next < 0) == (apart < 0) && std::abs((double)next) * tics > off ? (int32_t)(apart / tics) : next;
}

uint32_t ComputeFlyFacing(int gap, uint32_t to)
{
	return gap < 8 ? (uint32_t)gap << 29 : to;
}

Bank ComputeBank(Bank bank, uint32_t facing, int32_t most, int tic)
{
	const int64_t gone = (int64_t)tic - bank.tic;
	// [Doruk-Aksoy] One not drawn before, or not of late, starts level.
	if (bank.tic < 0 || gone < 1 || gone > kMostUndrawnTics)
	{
		bank = Bank();
		bank.facing = facing;
		bank.tic = tic;
		return bank;
	}
	const int32_t turned = (int32_t)(facing - bank.facing) / (int32_t)gone;
	bank.facing = facing;
	bank.tic = tic;
	for (int64_t k = 0; k < gone; k++)
	{
		bank.before = bank.lean;
		bank.rate += (turned - bank.rate) / 4;
		const int64_t wanted = std::min(std::max((int64_t)bank.rate * most / (6 * (int32_t)kDegree), -(int64_t)most), (int64_t)most);
		bank.lean += (int32_t)std::min(std::max((wanted - bank.lean) / 4, -(int64_t)most / 10), (int64_t)most / 10);
	}
	return bank;
}

}} // namespace zx::finechase
