// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The render copy's dynamic lights: each light as the renderer reads it and what it is linked to, taken between tics, since a tic moves, relinks and destroys lights while a frame draws.

#ifndef ZX_GAMECOPY_LIGHTS_H
#define ZX_GAMECOPY_LIGHTS_H

#include "m_fixed.h"

#include <vector>

namespace zx { namespace gamecopy {

// [rc4l] A dynamic light as the renderer reads it.
struct LightRecord
{
	unsigned int id;              // [rc4l] its render copy id
	const void *target;           // [rc4l] who carries it, compared and never read
	int targetRecord;             // [Doruk-Aksoy] its target's record index in the same fill, -1 for none, which the backend reads where it may not follow target
	fixed_t x, y, z;
	unsigned int linkGeneration;  // [Doruk-Aksoy] the light's link generation its links were collected at
	float radius;                 // [rc4l] GetRadius, how far it lights before r_lights_size
	int red, green, blue;
	float intensity;              // [Doruk-Aksoy] its GLDEFS intensity, multiplying the colour
	bool active, subtractive, additive, dontLightSelf;
	bool dontLightActors;         // [Doruk-Aksoy] GLDEFS dontlightactors: no sprite, model or particle takes its light
	bool dontLightOthers;         // [Doruk-Aksoy] GLDEFS dontlightothers: of actors and particles, only its carrier takes its light
	bool dontLightMap;            // [Doruk-Aksoy] GLDEFS dontlightmap or +DYNAMICLIGHT.DONTLIGHTMAP: no wall or flat takes its light
	bool attenuated;              // [Doruk-Aksoy] GLDEFS attenuate or an *Attenuated map light: a wall or flat takes it by the angle it arrives at
	bool spot;                    // [Doruk-Aksoy] a spot light, lighting only its cone
	float spotDirection[3];       // [Doruk-Aksoy] its facing negated, world x, y, z (ComputeSpotDirection)
	float spotCosInner, spotCosOuter;  // [Doruk-Aksoy] the cosines of its cone's inner and outer angles
	std::vector<unsigned> links;  // [rc4l] the subsectors it reached and numsubsectors plus each sidedef it lights, sorted
};

// [rc4l] Every dynamic light of the last fill, in thinker order.
const LightRecord *Lights(int &count);
// [rc4l] The lights linked to a subsector, as indices into Lights in its light list's order, NULL when none.
const int *SubsectorLights(int subsector, int &count);

// [rc4l] Takes every light and each subsector's light list, a light's links kept until a relink changes them; part of the fill.
// [Doruk-Aksoy] Swaps in the records the tic's end took when preTaken, as the actor records were.
void FillLights(bool listed, bool preTaken);
// [Doruk-Aksoy] As a tic ends, on the thread that ran it: every light's record, its target's record left for the fill to find.
void PreTakeLights();
// [Doruk-Aksoy] How many of the swapped-in records part from the lights taken now, why naming the first's member, for fua_copy_prescan_check.
int PreTakenLightsMissed(const char *&why);
// [rc4l] As a tic ends: each subsector's lights listed, for a fill to take when no light came or went since.
void ScanLights();
// [rc4l] Whether the subsector lights the tic's end listed differ from the game's now, for fua_copy_prescan_check.
bool LightListsMissed();
// [rc4l] Forgets the last level's lights.
void InitLights();

}} // namespace zx::gamecopy

#endif // ZX_GAMECOPY_LIGHTS_H
