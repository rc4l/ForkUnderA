// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: lead.h
//
// Description: The guess of where a player stands a tic on from their newest record,
// and two, over the map: one function for the server's rewind and a client's
// drawing.
//
//-----------------------------------------------------------------------------

#ifndef ZX_NETSNAPSHOT_LEAD_H
#define ZX_NETSNAPSHOT_LEAD_H

#include "basictypes.h"

class AActor;
class APlayerPawn;
struct secplane_t;

namespace zx { namespace netsnapshot {

struct SnapLeadPlace;
struct SnapLeadStill;
struct SnapLeadTold;

// [Kaori-Chani] The floor and ceiling the server's box, `inset` less in radius, finds at (x, y)
// with its bottom at z, as P_FindFloorCeiling does, and their planes, NULL for another height.
void FindBoxPlanes(AActor * pActor, fixed_t x, fixed_t y, fixed_t z, fixed_t inset,
	int64_t & floorZ, int64_t & ceilZ, const secplane_t *& pFloor, const secplane_t *& pCeil);

// [Kaori-Chani] How tall a player's record has them where reversed gravity hangs them from a
// ceiling, SnapLeadTold's `hang`, and 0 for any other.
fixed_t LeadHang(const APlayerPawn * pBody, WORD misc);

// [Kaori-Chani] A player's places a tic and two on from their record, by `pBody`'s size, which is
// left as it was; without one, or for one who goes through walls, with nothing in the way.
SnapLeadPlace LeadPlayer(SnapLeadStill & still, APlayerPawn * pBody, const SnapLeadTold & told);

} } // namespace zx::netsnapshot

#endif // ZX_NETSNAPSHOT_LEAD_H
