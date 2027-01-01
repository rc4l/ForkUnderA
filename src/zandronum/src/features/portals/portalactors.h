// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] Actors standing across a portal, which the render copy holds once more on its far side, UZDoom's touching_lineportallist and touching_sectorportallist.

#ifndef ZX_PORTALACTORS_H
#define ZX_PORTALACTORS_H

#include <vector>

namespace zx { namespace gamecopy { struct ActorRecord; } }

// [Doruk-Aksoy] The line portals things cross that lead back to each other, and the blockmap cells near them, listed again whenever the portal table changes.
void P_ListPairedPortals();

// [Doruk-Aksoy] The far-side records of the last fill's actors, each made from its actor's own, valid until the next call; empty on a level without such portals.
const std::vector<zx::gamecopy::ActorRecord> &P_ActorsAcrossPortals();

#endif
