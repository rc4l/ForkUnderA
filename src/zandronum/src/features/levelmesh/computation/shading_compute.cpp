// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/levelmesh/computation/shading_compute.h"

#include <cmath>

namespace zx { namespace levelmesh {

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

int ComputeLightLevel(int lightLevel, int relLight, bool weapon, const ShadingEnv &env, int blendFactor)
{
	if (lightLevel <= 0) return 0;
	const bool dark = env.lightMode == 2 || env.lightMode == 3 || (env.lightMode == 8 && blendFactor > 0);
	int light;
	if (dark && lightLevel < 192 && !weapon)
	{
		if (lightLevel > 100)
		{
			// [rc4l] RoundHalfEven rounds ties to even, as nearbyint does under the default rounding mode.
			light = (int)std::nearbyint((double)(192.f - (192 - lightLevel) * 1.87f));
			if (light + relLight < 20) light = 20 + (light + relLight - 20) / 5;
			else light += relLight;
		}
		else light = (lightLevel + relLight) / 5;
	}
	else light = lightLevel + relLight;
	// [Doruk-Aksoy] Fake contrast never turns a lit sector to 0.
	return Clamp(light, 1, 255);
}

float ComputeDoomNearLight(int level, int olight)
{
	if (level <= 0) return -1.f;
	return -(2.f + (float)Clamp(olight, 0, 255) + 256.f * (float)Clamp(level, 0, 255));
}

void ComputeDoomNearParms(float code, float &factor, float &dist)
{
	factor = 1.f;
	dist = 0.f;
	if (code > -2.f) return;
	const int packed = (int)(-code - 2.f);
	float olight = (float)(packed % 256);
	const float level = (float)(packed / 256);
	const float kMaxDist = 256.f, kThreshold = 96.f, kFactor = 0.75f;
	if (olight < kThreshold)
	{
		dist = (kMaxDist / 2) + (olight * kMaxDist / kThreshold / 2);
		olight = kThreshold;
	}
	else dist = kMaxDist;
	factor = 1.f + ((olight / level) - 1.f) * kFactor;
	if (factor == 1.f) dist = 0.f;
}

void ComputeLightColor(int light, unsigned color, int blendFactor, int lightMode, int &r, int &g, int &b)
{
	const int cr = (color >> 16) & 0xff, cg = (color >> 8) & 0xff, cb = color & 0xff;
	if (lightMode == 8) { r = cr; g = cg; b = cb; return; }
	if (blendFactor == 0)
	{
		r = cr * light / 255; g = cg * light / 255; b = cb * light / 255;
	}
	else
	{
		const int mix = light * (255 - blendFactor);
		r = (mix + cr * blendFactor) / 255; g = (mix + cg * blendFactor) / 255; b = (mix + cb * blendFactor) / 255;
	}
	r &= 0xff; g &= 0xff; b &= 0xff;
}

float ComputeDistFog(int distFog, bool softTable, int i)
{
	if (!softTable)
	{
		if (i < 164) return (float)((distFog >> 1) + distFog * (164 - i) / 164);
		if (i < 230) return (float)((distFog >> 1) - (distFog >> 1) * (i - 164) / (230 - 164));
		return 0.f;
	}
	if (i < 128) return 6.f + (distFog >> 1) + distFog * (128 - i) / 48;
	if (i < 216) return (216.f - i) / ((216.f - 128.f)) * distFog / 10;
	return 0.f;
}

float ComputeFogDensity(int lightLevel, unsigned fogColor, int sectorDensity, const ShadingEnv &env)
{
	if (env.lightMode & 4) return (float)(env.fogDensity ? env.fogDensity : 18);
	if (sectorDensity != 0) return (float)sectorDensity;
	if ((fogColor & 0xffffff) == 0)
		return env.lightMode != 8 ? ComputeDistFog(env.distFog, env.lightMode != 0, Clamp(lightLevel, 0, 255)) : 0.f;
	if (env.outsideFogDensity != 0 && (env.outsideFogColor >> 24) != 0xff &&
	    (fogColor & 0xffffff) == (env.outsideFogColor & 0xffffff))
		return (float)env.outsideFogDensity;
	if (env.fogDensity != 0) return (float)env.fogDensity;
	if (lightLevel < 248) return (float)Clamp(255 - lightLevel, 30, 255);
	return 0.f;
}

int ComputeSpriteFogLevel(int sectorLight, int lightLevel, unsigned fadeColor)
{
	// [Doruk-Aksoy] gl_sprite.cpp: foglevel is the sector's light as a byte, and gl_isBlack(Colormap.FadeColor) puts the sprite's own back.
	return (fadeColor & 0xffffff) == 0 ? lightLevel : Clamp(sectorLight, 0, 255);
}

Shading ComputeShading(const ShadingInput &in, const ShadingEnv &env)
{
	Shading s;
	int soft;
	if (env.fixedColormap)
	{
		s.r = s.g = s.b = 255 / 255.f;
		s.desaturation = 0;
		soft = 255;
	}
	else
	{
		int r, g, b;
		ComputeLightColor(ComputeLightLevel(in.lightLevel, in.relLight, false, env, in.blendFactor), in.lightColor, in.blendFactor,
			env.lightMode, r, g, b);
		s.r = r / 255.f; s.g = g / 255.f; s.b = b / 255.f;
		s.desaturation = in.desaturation;
		soft = Clamp(in.lightLevel + in.relLight, 0, 255);
	}
	s.softLight = env.lightMode == 8 ? soft / 255.f : -1.f;

	float density;
	unsigned color;
	if (env.fadeTable) { density = 70; color = 0x808080; }
	else if (!in.noFog && !env.fixedColormap)
	{
		density = ComputeFogDensity(in.fogLevel, in.fadeColor, in.fogDensity, env);
		color = in.fadeColor & 0xffffff;
	}
	else { density = 0; color = 0; }
	if (env.inSkybox) density += density / 2;

	// [rc4l] FRenderState::SetFog's scale, kept as it computes it so a disabled fog is the same -0 it stores.
	const float kScale = -1.442692f / 64000.f;
	if (density == 0 || env.fogMode == 0)
	{
		s.fogColor = 0;
		s.fogDensity = 0.f * kScale;
		s.fogMode = 0;
		return s;
	}
	// [Doruk-Aksoy] UZDoom's SetFog: Doom mode with black fog brightens near the eye, decided before an added-on surface's fog turns black.
	if (env.lightMode == 2 && color == 0 && !env.fixedColormap)
		s.softLight = ComputeDoomNearLight(ComputeLightLevel(in.lightLevel, in.relLight, false, env, in.blendFactor), in.lightLevel);
	if (in.additive) color = 0;
	s.fogColor = color;
	s.fogDensity = density * kScale;
	s.fogMode = color == 0 ? env.fogMode : -env.fogMode;
	if (env.lightMode == 8 && env.brightFog && color != 0) s.softLight = 255 / 255.f;
	return s;
}

bool ComputeSameShadingInput(const ShadingInput &a, const ShadingInput &b)
{
	return a.lightLevel == b.lightLevel && a.fogLevel == b.fogLevel && a.relLight == b.relLight && a.lightColor == b.lightColor && a.fadeColor == b.fadeColor &&
		a.blendFactor == b.blendFactor && a.desaturation == b.desaturation && a.fogDensity == b.fogDensity && a.noFog == b.noFog && a.additive == b.additive;
}

bool ComputeSameLevelShading(const ShadingEnv &a, const ShadingEnv &b)
{
	return a.lightMode == b.lightMode && a.ambient == b.ambient && a.fogMode == b.fogMode && a.distFog == b.distFog &&
		a.fadeTable == b.fadeTable && a.brightFog == b.brightFog && a.fogDensity == b.fogDensity &&
		a.outsideFogDensity == b.outsideFogDensity && a.outsideFogColor == b.outsideFogColor;
}

}} // namespace zx::levelmesh
