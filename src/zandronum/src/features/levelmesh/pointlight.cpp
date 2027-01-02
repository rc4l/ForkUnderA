// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/levelmesh/pointlight.h"
#include "features/dynlights/computation/shouldlight_compute.h"   // [Doruk-Aksoy] ComputeShouldLightActor, ComputeShouldLightDecal
#include "features/dynlights/computation/spotlight_compute.h"   // [Doruk-Aksoy] ComputeSpotFactor
#include "features/gamecopy/actors.h"   // [rc4l] ActorRecord
#include "features/gamecopy/lights.h"   // [rc4l] the light records and each subsector's light list
#include "features/hwrender/computation/lighttouch_compute.h"   // [rc4l] ComputeDynLightColor
#include "features/sprites/computation/spritelight_compute.h"   // [rc4l] ComputeSpriteLightTerm
#include "features/levelmesh/computation/modellight_compute.h"   // [Doruk-Aksoy] ComputeModelLightLink
#include "features/levelmesh/staticmesh.h"   // [Doruk-Aksoy] MeshPiece

#include "r_defs.h"
#include "r_state.h"
#include "vectors.h"   // [rc4l] FVector3
#include "c_cvars.h"

EXTERN_CVAR(Float, r_lights_size)
EXTERN_CVAR(Float, r_lights_intensity)

namespace zx { namespace levelmesh {

// [rc4l] gl_SetDynSpriteLight: the dynamic light at a point in a subsector, from the render copy's lights linked there in its light list's order, but not from a light `self` carries that does not light it.
void PointLight(fixed_t x, fixed_t y, fixed_t z, subsector_t *subsec, const void *self, bool actor, float out[3])
{
	int count;
	const int *linked = zx::gamecopy::SubsectorLights(int(subsec - subsectors), count);
	for (int i = 0; i < count; i++)
	{
		const zx::gamecopy::LightRecord *const at = zx::gamecopy::LightAt(linked[i]);
		if (at == NULL || !at->active) continue;
		const zx::gamecopy::LightRecord &light = *at;
		const bool carriesIt = light.target == self;
		const bool lit = actor
			? zx::dynlights::ComputeShouldLightActor({ light.dontLightSelf, light.dontLightOthers, light.dontLightActors }, carriesIt)
			: zx::dynlights::ComputeShouldLightDecal(light.dontLightSelf, light.dontLightMap, carriesIt);
		if (!lit) continue;
		// [Doruk-Aksoy] UZDoom's Displacements offset: the light as the point's portal group sees it.
		fixed_t lx = light.x, ly = light.y;
		if (!light.farPlaces.empty())
		{
			const int place = zx::dynlights::ComputeFarPlaceOf(light.farPlaces, subsec->sector->PortalGroup);
			if (place >= 0)
			{
				lx += fixed_t::FromRaw(light.farPlaces[place].dx);
				ly += fixed_t::FromRaw(light.farPlaces[place].dy);
			}
		}
		const float dist = FVector3(FIXED2FLOAT(x - lx), FIXED2FLOAT(y - ly), FIXED2FLOAT(z - light.z)).Length();
		const float radius = light.radius * r_lights_size;
		// [rc4l] gl_SetDynSpriteLight takes the light's colour without the additive scaling a surface's light has.
		float c[3];
		zx::hwrender::ComputeDynLightColor(light.red, light.green, light.blue, false, r_lights_intensity * light.intensity, c);
		// [Doruk-Aksoy] uzdoom@62afe5f0 GetDynSpriteLight: a spot's share of its light at this point scales what it adds.
		if (light.spot)
		{
			const float share = zx::dynlights::ComputeSpotFactor(FIXED2FLOAT(lx - x), FIXED2FLOAT(ly - y), FIXED2FLOAT(light.z - z),
				light.spotDirection, light.spotCosInner, light.spotCosOuter);
			if (share <= 0.f) continue;
			c[0] *= share; c[1] *= share; c[2] *= share;
		}
		const float bright = light.subtractive ? (float)FVector3(c[0], c[1], c[2]).Length() : 0.f;
		zx::sprites::ComputeSpriteLightTerm(dist, radius, c[0], c[1], c[2], light.subtractive, bright, out);
	}
}

// [rc4l] gl_SetDynSpriteLight for an actor, summed the way GL sums it.
void ActorLight(const zx::gamecopy::ActorRecord &self, float out[3])
{
	// [Doruk-Aksoy] UZDoom's NODYNAMICLIGHTING leaves an actor, and a player's weapon, to the sector's light alone.
	if (self.renderflags2 & RF2_NODYNAMICLIGHTING) return;
	PointLight(self.x, self.y, self.z + (self.height >> 1), self.subsector, self.who, true, out);
}

void ModelPixelLight(const zx::gamecopy::ActorRecord &self, bool perPixel, MeshPiece &mp)
{
	mp.perPixelLight = perPixel;
	mp.lightActor = zx::gamecopy::IndexOf(&self);
	mp.lightLink = ComputeModelLightLink(ComputeActorRenderRadius(FIXED2FLOAT(self.radius), self.renderradius),
		self.subsector != NULL ? int(self.subsector - subsectors) : -1);
}

void PointDynamicLight(fixed_t x, fixed_t y, fixed_t z, subsector_t *subsec, float out[3])
{
	out[0] = out[1] = out[2] = 0.f;
	if (subsec != NULL) PointLight(x, y, z, subsec, NULL, false, out);
}

}} // namespace zx::levelmesh
