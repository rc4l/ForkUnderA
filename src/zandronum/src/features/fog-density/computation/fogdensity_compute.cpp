// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fog-density/computation/fogdensity_compute.h"

namespace zx { namespace fogdensity {

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

int ComputeAcsFogDensity(int arg)
{
	return Clamp(arg / 2, 0, 255);
}

int ComputeUdmfFogDensity(int value)
{
	return Clamp(value, 0, 512) / 2;
}

}} // namespace zx::fogdensity
