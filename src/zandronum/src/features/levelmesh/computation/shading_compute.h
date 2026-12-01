// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] GL's light model as pure functions: what gl_SetColor and gl_SetFog leave in the render state for one surface.

#ifndef ZX_SHADING_COMPUTE_H
#define ZX_SHADING_COMPUTE_H

namespace zx { namespace levelmesh {

// [rc4l] The level and view settings GL's light model reads besides the surface, gathered by the caller.
struct ShadingEnv
{
	int      lightMode;          // [rc4l] glset.lightmode
	int      ambient;            // [rc4l] r_light_ambient, after the server's forced defaults
	int      fogMode;            // [rc4l] r_fogmode, after the server's forced defaults
	int      distFog;            // [rc4l] r_distfog, after the server's forced defaults
	bool     fixedColormap;      // [rc4l] a fixed colormap is on, as invulnerability and light amplification set
	bool     fadeTable;          // [rc4l] the level has a fade table (LEVEL_HASFADETABLE)
	bool     inSkybox;           // [rc4l] drawing inside a skybox, where fog is half as dense again
	bool     brightFog;          // [rc4l] glset.brightfog
	int      fogDensity;         // [rc4l] the level's fog density, halved as gl_SetFogParams keeps it
	int      outsideFogDensity;  // [rc4l] the outside fog's density, halved likewise
	unsigned outsideFogColor;    // [rc4l] the outside fog's PalEntry::d, alpha included
};

// [rc4l] One surface's light and colormap, as GL's walk hands them to gl_SetColor and gl_SetFog.
struct ShadingInput
{
	int      lightLevel;
	int      fogLevel;       // [Doruk-Aksoy] the light level gl_SetFog is given: lightLevel, or a sprite's ComputeSpriteFogLevel
	int      relLight;
	unsigned lightColor;     // [rc4l] FColormap::LightColor
	unsigned fadeColor;      // [rc4l] FColormap::FadeColor
	int      blendFactor;
	int      desaturation;
	int      fogDensity;     // [Doruk-Aksoy] the sector's own fog density (FColormap::fogDensity), 0 for the level's rules
	bool     noFog;          // [rc4l] gl_SetFog given no colormap, as a mirror surface is
	bool     additive;       // [rc4l] fogged to black, as gl_SetFog fogs an added-on surface
};

// [rc4l] What the shader reads for the surface: vColor, uLightLevel, uFogDensity, uFogColor, uFogEnabled and the desaturation.
struct Shading
{
	float    r, g, b;
	float    softLight;      // [rc4l] 0..1 in software lighting (light mode 8), else -1; [Doruk-Aksoy] in Doom mode (2) with black fog, ComputeDoomNearLight's code
	float    fogDensity;     // [rc4l] scaled by -log2(e)/64000, ready for exp2()
	unsigned fogColor;       // [rc4l] packed rgb
	int      fogMode;        // [rc4l] 0 off, the fog mode for black fog, its negative for coloured fog
	int      desaturation;
};

// [rc4l] gl_CalcLightLevel: a sector light after the light mode's curve, the ambient floor and the relative light.
// [Doruk-Aksoy] As UZDoom's CalcLightLevel (GZDoom ad2993950a, 36f87b7135): the dark curve for modes 2 and 3 (and 8 with a blend factor), no ambient floor, at least 1.
int ComputeLightLevel(int lightLevel, int relLight, bool weapon, const ShadingEnv &env, int blendFactor = 0);

// [Doruk-Aksoy] Doom mode's brightening near the eye (UZDoom's SetShaderLight) as the shader decodes it: -(2 + olight + 256 * level) from the light after the mode's curve and the sector's own, -1 (none) for a level of 0 or less.
float ComputeDoomNearLight(int level, int olight);

// [Doruk-Aksoy] A near-light code's light factor and distance as gl_SetShaderLight sets them and the shader's fuaDoomNear derives them; 1 and 0 (none) for a code that is not one.
void ComputeDoomNearParms(float code, float &factor, float &dist);

// [rc4l] gl_CalcLightColor: the light colour scaled by the light level, or mixed by the blend factor, as bytes.
void ComputeLightColor(int light, unsigned color, int blendFactor, int lightMode, int &r, int &g, int &b);

// [rc4l] One entry of r_distfog's black-fog table, the software-light table when softTable is set.
float ComputeDistFog(int distFog, bool softTable, int light);

// [rc4l] gl_GetFogDensity: the fog density a light level and fog colour get under the level's fog rules.
// [Doruk-Aksoy] As UZDoom's GetFogDensity, a sector's own density beats every rule but DoomLegacy light mode's.
float ComputeFogDensity(int lightLevel, unsigned fogColor, int sectorDensity, const ShadingEnv &env);

// [Doruk-Aksoy] GLSprite::Draw's foglevel: the sector's light clamped to a byte, so a Bright sprite fogs as its room does, or the sprite's own light level under black fog.
int ComputeSpriteFogLevel(int sectorLight, int lightLevel, unsigned fadeColor);

// [rc4l] gl_SetColor then gl_SetFog for one surface, as the render state holds them afterwards.
Shading ComputeShading(const ShadingInput &in, const ShadingEnv &env);

// [Doruk-Aksoy] Whether two surfaces' shading inputs are the same in every field, so under one environment the first's shading serves the second.
bool ComputeSameShadingInput(const ShadingInput &a, const ShadingInput &b);

// [rc4l] Whether a level surface baked under a is shaded as it would be under b: every setting but the fixed colormap and the skybox, which a level surface is baked without.
bool ComputeSameLevelShading(const ShadingEnv &a, const ShadingEnv &b);

}} // namespace zx::levelmesh

#endif // ZX_SHADING_COMPUTE_H
