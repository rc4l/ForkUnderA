// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a TEAMINFO team is kept for the running game, as UZDoom's FTeam::ParseTeamDefinition decides.

#ifndef ZX_TEAMGAME_COMPUTE_H
#define ZX_TEAMGAME_COMPUTE_H

namespace zx {

// [Doruk-Aksoy] A team's game state before any Game line: kept unless a Game line names only other games.
const int kTeamGameUnset = -1;

// [Doruk-Aksoy] uzdoom@62afe5f0a9: the state after one Game line, kept for good once a line says Any or names the running game.
int ComputeTeamGameLine(int state, bool any, bool runningGame);

// [Doruk-Aksoy] Whether a team whose Game lines left this state is kept.
bool ComputeTeamKept(int state);

} // namespace zx

#endif
