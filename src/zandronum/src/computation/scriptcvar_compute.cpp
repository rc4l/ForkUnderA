// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whose value GetCVar reads for a user cvar; see scriptcvar_compute.h.

#include "scriptcvar_compute.h"

namespace zx {

int ComputeUserCVarPlayer(int activatorPlayer, bool server, int consolePlayer)
{
	if (activatorPlayer >= 0) return activatorPlayer;
	return server ? -1 : consolePlayer;
}

} // namespace zx
