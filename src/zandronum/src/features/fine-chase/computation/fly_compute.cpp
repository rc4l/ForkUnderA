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

int64_t ComputeFlyHeight(int64_t wanted, int64_t floor, int64_t ceiling, int64_t height, int64_t margin)
{
	return std::max(std::min(wanted, ceiling - height - margin), std::min(floor + margin, std::max(ceiling - height, floor)));
}

bool ComputeDives(int64_t distance, int64_t cruise, bool sees)
{
	return sees && cruise > 0 && distance > cruise && distance < cruise * 4;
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
	bank.lean += (int32_t)((wanted - bank.lean) / 8);
	return bank;
}

}} // namespace zx::finechase
