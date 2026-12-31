// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A_fua_Chase's flyers: heights in smooth curves, over edges before they are there, and dives from fua_CruiseHeight; and fua_BankAngle's lean, which is only drawn.
#ifndef ZX_FINECHASE_FLY_H
#define ZX_FINECHASE_FLY_H

#include <cstdint>

#include "tables.h"

class AActor;

namespace zx { namespace finechase {

// [Doruk-Aksoy] Notes the floors and ceilings over the cells of the way a flyer follows, for its next heights; no cells for no way.
void LookAlong(AActor *actor, const int *cells, int count);
// [Doruk-Aksoy] A chase call: picks the height it flies at along this heading, distance in sixteenths to where it goes; true while it dives.
bool PickHeight(AActor *actor, angle_t heading, int64_t distance);
// [Doruk-Aksoy] Whether one that dives flies off now, to come round for the next dive, by its course's peel.
bool PeelsOff(AActor *actor);
// [Doruk-Aksoy] The engine's floating, for a tic: true for a flyer of A_fua_Chase, whose height it moved in the engine's place.
bool Soar(AActor *actor);
// [Doruk-Aksoy] Leans the drawn flyer into the turn it is drawn making this tic, true while it leans; may run on any thread, one at a time for an actor.
bool LeanDrawn(AActor &live, angle_t facing, angle_t &roll, angle_t &prevRoll);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_FLY_H
