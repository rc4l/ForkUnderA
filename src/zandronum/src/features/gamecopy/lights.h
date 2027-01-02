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
	int slot;                     // [Doruk-Aksoy] the number the subsectors' light lists name it by (ADynamicLight::rcSlot)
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
// [Doruk-Aksoy] Light n of the last fill drawn at another point until the next fill, and how often that was done, for whoever keeps the lights between frames; the main thread's, before a frame's views.
void MoveLight(int n, fixed_t x, fixed_t y, fixed_t z);
unsigned LightsMoved();
// [Doruk-Aksoy] The lights linked to a subsector by slot, in its light list's order, NULL when none.
const int *SubsectorLights(int subsector, int &count);
// [Doruk-Aksoy] One more than the highest slot a light of the last fill has.
int LightSlots();
// [Doruk-Aksoy] The light of the last fill a slot names, NULL when none does.
const LightRecord *LightAt(int slot);

// [rc4l] Takes every light and each subsector's light list, a light's links kept until a relink changes them; part of the fill.
// [Doruk-Aksoy] A subsector's list is kept until a light joins or leaves it, as the tic's end read it when listed.
// [Doruk-Aksoy] Swaps in the records the tic's end took when preTaken, as the actor records were.
void FillLights(bool listed, bool preTaken);
// [Doruk-Aksoy] As a tic ends, on the thread that ran it: every light's record, its target's record left for the fill to find.
void PreTakeLights();
// [Doruk-Aksoy] How many of the swapped-in records part from the lights taken now, why naming the first's member, for fua_copy_prescan_check.
int PreTakenLightsMissed(const char *&why);
// [Doruk-Aksoy] As a tic ends: the lights of each subsector a light joined or left since the last fill read, for a fill to take when no thinker came or went since.
void ScanLights();
// [Doruk-Aksoy] How many subsectors' kept light lists differ from the game's after a fill, for fua_copy_prescan_check.
int LightListsMissed();
// [rc4l] Forgets the last level's lights.
void InitLights();

}} // namespace zx::gamecopy

#endif // ZX_GAMECOPY_LIGHTS_H
