// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/time-scale/timescale.h"
#include "features/time-scale/computation/timescale_compute.h"
#include "features/net-session/netrole.h"

#include "c_cvars.h"
#include "doomtype.h"   // [MGOOOOOO] Printf
#include "i_tictime.h"

// [MGOOOOOO] uzdoom@3842071b23's i_timescale (refused below 0.05 as uzdoom@fabe772833 has it), a dev-mode tool here, as tests run the game faster than real time with it.
CUSTOM_CVAR(Float, i_timescale, 1.f, CVAR_NOINITCALL | CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
{
	if (zx::timescale::ComputeScaleMilli(self) == 0)
	{
		Printf("i_timescale must be between 0.05 and 100.\n");
		self = 1.f;
	}
}

namespace zx { namespace timescale {

void Apply()
{
	const unsigned int scale = ComputeEffectiveScaleMilli(ComputeScaleMilli(i_timescale), zx::net::IsServer() || zx::net::IsClient());
	if (scale != TIC_GetClockScaleMilli())
		TIC_SetClockScaleMilli(scale);
}

}} // namespace zx::timescale
