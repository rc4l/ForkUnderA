// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which screen the intermission draws, kept up while it leaves for the next map.

#ifndef ZX_INTERMISSIONSCREEN_COMPUTE_H
#define ZX_INTERMISSIONSCREEN_COMPUTE_H

namespace zx {

// [Doruk-Aksoy] The state's own screen, or once it is `leaving`, the last one drawn, which the next map's wipe starts from.
int ComputeIntermissionScreen(int state, int lastDrawn, int leaving);

} // namespace zx

#endif
