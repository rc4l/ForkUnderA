// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehweapons_compute.h"

namespace zx { namespace mbf21 {

int ComputeDehAmmoUse(int kind, int classUse, int attackUse, int bfgCells)
{
	switch (kind)
	{
	case kFireConsumeAmmo:
		return classUse;
	case kFireAttack:
		return attackUse < 0 ? bfgCells : attackUse;
	default:
		return 0;
	}
}

}} // namespace zx::mbf21
