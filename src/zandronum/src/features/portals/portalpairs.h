// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] The line portals things cross that lead back to each other, and where a sprite may stand across one.

#ifndef ZX_PORTALPAIRS_H
#define ZX_PORTALPAIRS_H

#include <vector>

#include "m_fixed.h"

// [Doruk-Aksoy] UZDoom goes no further for a sprite across a portal, however wide the actor.
const fixed_t kPairedReach = 128 * FRACUNIT;

// [Doruk-Aksoy] Listed again whenever the portal table changes.
void P_ListPairedPortals();

// [Doruk-Aksoy] Their slots in linePortals, and whether a point is near enough to one for an actor there to stand across it.
const std::vector<unsigned> &P_PairedPortals();
bool P_NearPairedPortal(fixed_t x, fixed_t y);

#endif
