// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whose value ACS and DECORATE GetCVar read for a user (userinfo) cvar.

#ifndef ZX_SCRIPTCVAR_COMPUTE_H
#define ZX_SCRIPTCVAR_COMPUTE_H

namespace zx {

// [Doruk-Aksoy] The activator's player, else the local player on any machine with one (UZDoom reads none offline), else -1 on a server.
int ComputeUserCVarPlayer(int activatorPlayer, bool server, int consolePlayer);

} // namespace zx

#endif
