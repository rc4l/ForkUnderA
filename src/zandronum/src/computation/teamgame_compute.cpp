// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/teamgame_compute.h"

namespace zx {

int ComputeTeamGameLine(int state, bool any, bool runningGame)
{
	if (any || runningGame)
		return 1;
	return state == kTeamGameUnset ? 0 : state;
}

bool ComputeTeamKept(int state)
{
	return state != 0;
}

} // namespace zx
