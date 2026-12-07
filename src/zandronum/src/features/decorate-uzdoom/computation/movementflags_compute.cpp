// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "movementflags_compute.h"

namespace zx { namespace decorateuzdoom {

bool ComputeMonsterFallsHurt(bool levelMonsterFallingDamage, bool fallDamageFlag)
{
	return levelMonsterFallingDamage || fallDamageFlag;
}

bool ComputeMoveSpeedCapped(bool wallRunPlayer, bool inWater, bool crouching, bool noFriction)
{
	return wallRunPlayer || ((inWater || crouching) && !noFriction);
}

bool ComputeSpectralInflictor(bool spectral, bool isPuff)
{
	return spectral && !isPuff;
}

}} // namespace zx::decorateuzdoom
