// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@1dcbe43d95, uzdoom@8b4d85f0d7: the lights DECORATE attaches to one actor by id (A_AttachLightDef, A_AttachLight, A_RemoveLight), as plain values.
#ifndef ZX_ATTACHLIGHT_COMPUTE_H
#define ZX_ATTACHLIGHT_COMPUTE_H

namespace zx { namespace attachlight {

// [Doruk-Aksoy] One attached light: a GLDEFS definition by name, or A_AttachLight's own type, colour, sizes and flags.
struct UserLight
{
	int id = 0;	// [Doruk-Aksoy] Its lightid's name index.
	int def = 0;	// [Doruk-Aksoy] The GLDEFS definition's name index, 0 for a light A_AttachLight describes.
	int type = 0;
	unsigned color = 0;	// [Doruk-Aksoy] 0xAARRGGBB, as a DECORATE colour holds it.
	int radius1 = 0, radius2 = 0, flags = 0;
};

// [Doruk-Aksoy] UZDoom's LightFlag bits, which A_AttachLight's flags take.
enum
{
	kSubtractive = 1,
	kAdditive = 2,
	kDontLightSelf = 4,
	kAttenuate = 8,
	kNoShadowmap = 16,
	kDontLightActors = 32,
	kSpot = 64,
	kDontLightOthers = 128,
	kDontLightMap = 256,
};

// [Doruk-Aksoy] What a described light's definition holds, filled as UZDoom's AttachLightDirect fills it with the defaults DECORATE cannot pass.
struct LightProps
{
	int type;
	int red, green, blue;
	int intensity, secondaryIntensity;
	bool subtractive, additive, dontLightSelf, attenuate, noShadowmap, dontLightActors, spot, dontLightOthers, dontLightMap;
	float spotInner, spotOuter;
	bool explicitPitch;
	float spotPitch;
	float lightDefIntensity;
};

LightProps ComputeDirectLightProps(const UserLight &light);

// [Doruk-Aksoy] The index of the light attached as `id`, or -1.
int ComputeFindUserLight(const UserLight *lights, unsigned count, int id);
// [Kaori-Chani] Whether two lists hold the same lights in the same order, every field alike.
bool ComputeSameUserLights(const UserLight *a, unsigned countA, const UserLight *b,
	unsigned countB);

} }

#endif
