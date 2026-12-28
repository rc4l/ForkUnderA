// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which of the map, the mod and the server says who follows the flow maps.
#ifndef ZX_SMARTCHASE_SETTING_COMPUTE_H
#define ZX_SMARTCHASE_SETTING_COMPUTE_H

namespace zx { namespace smartchase {

// [Doruk-Aksoy] A MAPINFO map's or GAMEINFO's `fua_smartchase`; Unset is 0 so a zero-initialised table already says nothing.
enum class Who : unsigned char { Unset, Nobody, Flagged, Everyone };

// [Doruk-Aksoy] The choice a `fua_smartchase = 0|1|2` key wrote, or false for a number that is none.
bool ComputeWhoFromKey(int value, Who &who);

// [Doruk-Aksoy] The map's own choice, else GAMEINFO's, else the server's sv_fua_smartchase, as that cvar counts.
int ComputeSetting(Who map, Who game, int cvar);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_SETTING_COMPUTE_H
