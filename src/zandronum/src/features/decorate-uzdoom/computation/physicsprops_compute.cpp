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

int ComputeViewBobAngle(int time, int64_t speed)
{
	if (speed <= 0)
		return 0;
	return static_cast<int>(((static_cast<int64_t>(time % 65536) << 29) / speed) & 8191);
}

int64_t ComputeViewBobHeight(int64_t bob, int64_t viewBob)
{
	const int64_t most = 3 << 15;
	const int64_t held = viewBob < 0 ? 0 : viewBob > most ? most : viewBob;
	return (bob * held) >> 16;
}

float ComputeWeaponScaleY(int64_t scale)
{
	return scale == (int64_t(1) << 16) * 6 / 5 ? 1.2f : static_cast<float>(static_cast<double>(scale) / 65536.0);
}

int ComputeLookAdjust(int look, bool armed, float fovScale, float lookScale)
{
	if (!armed) return look;
	if (fovScale > 0) look = static_cast<int>(look * fovScale);
	if (lookScale > 0) look = static_cast<int>(look * lookScale);
	return look;
}

}} // namespace zx::decorateuzdoom
