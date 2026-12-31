// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/setting_compute.h"

namespace zx { namespace smartchase {

bool ComputeWhoFromKey(int value, Who &who)
{
	if (value < 0 || value > 2)
		return false;
	who = (Who)(value + 1);
	return true;
}

int ComputeSetting(Who map, Who game, int cvar)
{
	const Who who = map != Who::Unset ? map : game;
	return who != Who::Unset ? (int)who - 1 : cvar;
}

}} // namespace zx::smartchase
