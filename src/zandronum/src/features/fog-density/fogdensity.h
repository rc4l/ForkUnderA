// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] features/fog-density's engine half: the setter ACS shares with the netcode's client side.

#ifndef ZX_FOGDENSITY_H
#define ZX_FOGDENSITY_H

#include "features/fog-density/computation/fogdensity_compute.h"

namespace zx { namespace fogdensity {

// [Doruk-Aksoy] Gives each sector tagged `tag` this halved fog density, as ACS SetFogDensity does; a server sends it with the sector's other state.
void SetFogDensity(int tag, int density);

}} // namespace zx::fogdensity

#endif
