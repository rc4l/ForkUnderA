// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

// [Doruk-Aksoy] Where a player's shot must point to land on what the crosshair is on (sv_accuratecrosshair), kept engine-free so it is unit-tested.
#ifndef ZX_ACCURATEAIM_COMPUTE_H
#define ZX_ACCURATEAIM_COMPUTE_H

#include <cstdint>

namespace zx { namespace accurateaim {

// [Doruk-Aksoy] A point or a direction of the map, in map units.
struct AimVec
{
	double x, y, z;
};

// [Doruk-Aksoy] An aim as the engine keeps it: a turn in binary angle units and a pitch in the same units, positive down.
struct AimTurn
{
	uint32_t angle;
	int32_t pitch;
};

// [Doruk-Aksoy] Nothing nearer than this turns a shot further, or a wall in the player's face would fire it sideways; Q-Zandronum's cutoff is 61 units.
const double kNearestAim = 64.0;

// [Doruk-Aksoy] The turn from a muzzle to the point the eye sees at this distance along unit direction dir; straight up or down over the muzzle keeps the asked angle.
AimTurn ComputeMuzzleAim(const AimVec &eye, const AimVec &dir, double distance, const AimVec &muzzle, uint32_t angle);

// [Doruk-Aksoy] The nearest turn the sine table (8192 steps) holds, since a shot drops what is under a step and would fly up to a whole one off.
uint32_t ComputeNearestFineTurn(uint32_t turn);

// [Doruk-Aksoy] What decides whether a player's missile would fly through an actor, so the sight line looks past it too.
struct AimPassFacts
{
	bool shotPassesActors;		// +THRUACTORS
	bool actorIsGhost, shotPassesGhosts;
	bool actorIsSpectral, shotIsSpectral;
	bool sharedThruBits;
	bool shooterSpecies;		// the actor is the shooter's species and the shot has +MTHRUSPECIES
	bool untouchableAlly;		// sv_shootthroughallies
};

// [Doruk-Aksoy] Whether the sight line looks past an actor the shot would pass.
bool ComputeAimPasses(const AimPassFacts &facts);

}} // namespace zx::accurateaim

#endif
