// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// Description: Why a networked actor is left out of a frame's capture, which a client reads as a
// leave: a spectator's pawn, carried inventory, or a hide where the map resets. Pure: capture.cpp
// asks it for each actor its walk takes.
//

#ifndef __SNAP_CENSUS_COMPUTE_H__
#define __SNAP_CENSUS_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] Why a networked actor is left out of a frame's capture, which a client reads as a leave.
enum SnapCensusAbsence
{
	SNAPCENSUS_PRESENT = 0,
	SNAPCENSUS_SPECTATOR,		// a spectator's pawn, which a mirror would draw as a body
	SNAPCENSUS_OWNED,			// carried inventory, which the inventory commands carry
	SNAPCENSUS_HIDDEN,			// hidden instead of destroyed where the map resets, never shown again
	// [Kaori-Chani] A map thing each client spawns itself, which stock's full update skips too.
	SNAPCENSUS_CLIENTSPAWNED,
};

// [Doruk-Aksoy] Whether and why the census leaves an actor out, the first reason that holds winning.
SnapCensusAbsence ComputeCensusAbsence(bool spectatorPawn, bool ownedInventory,
	bool hiddenInsteadOfDestroyed, bool clientSpawnedMapThing);

}} // namespace zx::netsnapshot

#endif // __SNAP_CENSUS_COMPUTE_H__
