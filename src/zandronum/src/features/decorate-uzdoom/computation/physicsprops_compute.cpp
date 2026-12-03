// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "physicsprops_compute.h"

#include <cstdint>

namespace zx { namespace decorateuzdoom {

int64_t ComputeBobPosition(int phase, int maptime, int64_t factor)
{
	return (static_cast<int64_t>(phase) << 16) + static_cast<int64_t>(maptime) * factor;
}

int64_t ComputeBobStrength(int64_t offset, int64_t strength)
{
	return (offset * strength) >> 16;
}

bool ComputeWaterClimbs(int64_t speed)
{
	return speed != 0;
}

int64_t ComputeDropAmmoFactor(int64_t skillFactor, int64_t multiplier)
{
	return (skillFactor * multiplier) >> 16;
}

}} // namespace zx::decorateuzdoom
