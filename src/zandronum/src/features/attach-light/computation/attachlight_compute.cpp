// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/attach-light/computation/attachlight_compute.h"

namespace zx { namespace attachlight {

LightProps ComputeDirectLightProps(const UserLight &light)
{
	LightProps p;
	p.type = light.type;
	p.red = int((light.color >> 16) & 0xff);
	p.green = int((light.color >> 8) & 0xff);
	p.blue = int(light.color & 0xff);
	p.intensity = light.radius1;
	p.secondaryIntensity = light.radius2;
	p.subtractive = (light.flags & kSubtractive) != 0;
	p.additive = (light.flags & kAdditive) != 0;
	p.dontLightSelf = (light.flags & kDontLightSelf) != 0;
	p.attenuate = (light.flags & kAttenuate) != 0;
	p.noShadowmap = (light.flags & kNoShadowmap) != 0;
	p.dontLightActors = (light.flags & kDontLightActors) != 0;
	p.spot = (light.flags & kSpot) != 0;
	p.dontLightOthers = (light.flags & kDontLightOthers) != 0;
	p.dontLightMap = (light.flags & kDontLightMap) != 0;
	// [Doruk-Aksoy] A_AttachLight's spoti, spoto, spotp and intensity defaults, which UZDoom's DECORATE has no way to pass.
	p.spotInner = 10.f;
	p.spotOuter = 25.f;
	p.explicitPitch = true;
	p.spotPitch = 0.f;
	p.lightDefIntensity = 1.f;
	return p;
}

int ComputeFindUserLight(const UserLight *lights, unsigned count, int id)
{
	for (unsigned i = 0; i < count; i++)
	{
		if (lights[i].id == id) return int(i);
	}
	return -1;
}

bool ComputeSameUserLights(const UserLight *a, unsigned countA, const UserLight *b,
	unsigned countB)
{
	if (countA != countB) return false;
	for (unsigned i = 0; i < countA; i++)
	{
		const UserLight &x = a[i], &y = b[i];
		if (x.id != y.id || x.def != y.def || x.type != y.type || x.color != y.color
			|| x.radius1 != y.radius1 || x.radius2 != y.radius2 || x.flags != y.flags)
			return false;
	}
	return true;
}

} }
