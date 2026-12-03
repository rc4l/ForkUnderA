// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] UZDoom's ThruBits rules (uzdoom@62afe5f0a9 p_map.cpp), the actor groups that pass through each other.
#ifndef ZX_THRUBITS_COMPUTE_H
#define ZX_THRUBITS_COMPUTE_H

#include <cstdint>

namespace zx { namespace thrubits {

// [Doruk-Aksoy] Mirror actor.h's flag bits, static_asserted where the engine includes this.
enum : uint32_t
{
	kThruGhost = 0x00004000,		// MF2_THRUGHOST
	kThruActors = 0x00100000,		// MF2_THRUACTORS
	kThruSpecies = 0x00000002,		// MF6_THRUSPECIES
	kAllowThruFlags = 0x00400000,	// MF7_ALLOWTHRUFLAGS
	kAllowThruBits = 0x00008000,	// MF8_ALLOWTHRUBITS
};

// [Doruk-Aksoy] Whether two actors pass through each other: a shared ThruBits bit with ALLOWTHRUBITS on either (PIT_CheckThing, P_TeleportMove, P_TestMobjZ).
bool ComputeThruBitsPass(uint32_t moverBits, uint32_t moverFlags8, uint32_t otherBits, uint32_t otherFlags8);

// [Doruk-Aksoy] What a hitscan's or a rail's puff lets the shot pass, which only a puff with ALLOWTHRUFLAGS asks for (P_LineAttack, P_RailAttack).
struct PuffThru
{
	bool thruActors;
	bool thruSpecies;
	bool thruGhosts;
	bool useThruBits;
	uint32_t thruBits;
};

// [Doruk-Aksoy] The puff's rules from its flag words and its ThruBits.
PuffThru ComputePuffThru(uint32_t flags2, uint32_t flags6, uint32_t flags7, uint32_t flags8, uint32_t thruBits);

// [Doruk-Aksoy] Whether the shot passes an actor by its puff's rules (CheckForActor, ProcessRailHit); the species is only asked when the puff passes its own.
template <class SameSpecies>
bool ComputePuffPasses(const PuffThru &puff, uint32_t actorBits, bool actorIsGhost, SameSpecies sameSpecies)
{
	return puff.thruActors || (puff.useThruBits && (puff.thruBits & actorBits) != 0) || (puff.thruGhosts && actorIsGhost)
		|| (puff.thruSpecies && sameSpecies());
}

}} // namespace zx::thrubits

#endif
