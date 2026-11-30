// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A model lit per pixel as uzdoom@62afe5f0 lights one.
#include "features/levelmesh/computation/modellight_compute.h"
#include "features/dynlights/computation/shouldlight_compute.h"

namespace zx { namespace levelmesh {

bool ComputeModelPerPixelLight(bool enabled, bool voxel, bool noPerPixelLighting, bool shadow, bool spritesTakeDynamicLight, bool fullbright, bool noDynamicLighting)
{
	return enabled && !voxel && !noPerPixelLighting && !shadow && spritesTakeDynamicLight && !fullbright && !noDynamicLighting;
}

float ComputeActorRenderRadius(float radius, float renderRadius)
{
	return radius > renderRadius ? radius : renderRadius;
}

int ComputeModelLightLink(float renderRadius, int subsector)
{
	return renderRadius <= kModelLightOptimizationRadius && subsector >= 0 ? subsector + 1 : 0;
}

void ComputeActorLightWords(bool perPixel, bool gpuSurface, int actorIndex, int lightLink, const float cpuLight[3], bool usesCpuLight, float out[4])
{
	if (perPixel && gpuSurface)
	{
		out[0] = (float)(actorIndex + 1);
		out[1] = (float)lightLink;
		out[2] = 0.f;
		out[3] = 2.f;
		return;
	}
	out[0] = cpuLight[0];
	out[1] = cpuLight[1];
	out[2] = cpuLight[2];
	out[3] = usesCpuLight ? 1.f : 0.f;
}

int ComputeLightActorFlags(bool dontLightSelf, bool dontLightOthers, bool dontLightActors)
{
	return (dontLightSelf ? 1 : 0) | (dontLightOthers ? 2 : 0) | (dontLightActors ? 4 : 0);
}

bool ComputeModelTakesLight(int flags, int carrier, int actor)
{
	const bool carriesIt = carrier > 0 && carrier == actor;
	return zx::dynlights::ComputeShouldLightActor({ (flags & 1) != 0, (flags & 2) != 0, (flags & 4) != 0 }, carriesIt);
}

}} // namespace zx::levelmesh
