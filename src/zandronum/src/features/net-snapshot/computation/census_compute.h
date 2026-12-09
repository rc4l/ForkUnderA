// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// Description: Why a networked actor is left out of a frame's capture, which a client reads as a
// leave: a spectator's pawn, carried inventory, or a hide where the map resets; and the shooter an
// id's enter carries. Pure: capture.cpp asks it for each actor its walk takes.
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

// [Kaori-Chani] The shooter an id's enter carries: the one found at the capture it entered at, kept
// while its missile holds a target, as the explosion clears the missile bit it is found by.
unsigned int ComputeEnterShooter(bool entering, bool hasTarget, unsigned int kept,
	unsigned int found);

// [Kaori-Chani] A client's shooter for an id: one a property set told, standing over the enter's.
unsigned int ComputeGhostShooter(unsigned int enterShooter, bool told, unsigned int toldShooter);

}} // namespace zx::netsnapshot

#endif // __SNAP_CENSUS_COMPUTE_H__
