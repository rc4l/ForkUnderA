// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The sector light and fog as GLSL functions of their inputs, shared by the world shader and the horizon pass so they cannot drift.

#ifndef ZX_DGLIGHT_GLSL_H
#define ZX_DGLIGHT_GLSL_H

#define FUA_SECTOR_LIGHT_GLSL \
	/* [Doruk-Aksoy] UZDoom's R_ZDoomColormap clamped as R_DoomLightingEquation clamps it: the colormap index at view depth z, uShadeVis.x its uGlobVis, never darker than 31/32 (the old GZDoom ramp went to black). */ \
	"float R_DoomLightingEquation(float light, float z) {\n" \
	"    float L = light * 255.0;\n" \
	"    float vis = min(uShadeVis.x / max(z, 0.0001), 24.0 / 32.0);\n" \
	"    float shade = 2.0 - (L + 12.0) / 128.0;\n" \
	"    return clamp((shade - vis) * 31.0, 0.0, 31.0) / 32.0;\n" \
	"}\n" \
	/* [rc4l] The distance fog is measured by: view depth for the plain mode, radial for the other. */ \
	"float fuaFogDist(float fogMode, vec4 pixelPos, vec3 eye) {\n" \
	"    return (abs(fogMode) < 1.5) ? pixelPos.w : max(16.0, distance(pixelPos.xyz, eye));\n" \
	"}\n" \
	/* [rc4l] exp2 of density times distance. */ \
	"float fuaFogFactor(float fogMode, float fogDensity, vec4 pixelPos, vec3 eye) {\n" \
	"    if (fogMode == 0.0) return 0.0;\n" \
	"    return exp2(fogDensity * fuaFogDist(fogMode, pixelPos, eye));\n" \
	"}\n" \
	/* [Doruk-Aksoy] Doom mode's brightening near the eye, UZDoom's SetShaderLight and getLightColor: code is olight + 256 * level (ComputeDoomNearLight). */ \
	"float fuaDoomNear(float code, float fogdist) {\n" \
	"    float olight = mod(code, 256.0);\n" \
	"    float level = floor(code / 256.0);\n" \
	"    float lightdist = 256.0;\n" \
	"    if (olight < 96.0) { lightdist = 128.0 + olight * 256.0 / 96.0 / 2.0; olight = 96.0; }\n" \
	"    float lightfactor = 1.0 + ((olight / level) - 1.0) * 0.75;\n" \
	"    if (lightfactor == 1.0 || fogdist >= lightdist) return 1.0;\n" \
	"    return lightfactor - (fogdist / lightdist) * (lightfactor - 1.0);\n" \
	"}\n" \
	/* [rc4l] The light colour before the texture: the Doom ramp, or plain fog's darkening, capped. */ \
	/* [Doruk-Aksoy] Measured at the fragment, radially for the software ramp under r_fogmode 2 (uShadeEnv.z) as UZDoom does. */ \
	"vec3 fuaSectorLight(vec3 color, float softLight, float fogMode, float fogfactor, vec4 pixelPos, vec3 eye) {\n" \
	"    if (softLight >= 0.0) {\n" \
	"        float z = (uShadeEnv.z == 2.0) ? distance(pixelPos.xyz, eye) : pixelPos.w;\n" \
	"        color *= 1.0 - R_DoomLightingEquation(softLight, z);\n" \
	"    } else if (fogMode > 0.0) {\n" \
	"        if (softLight <= -2.0) color *= fuaDoomNear(-softLight - 2.0, fuaFogDist(fogMode, pixelPos, eye));\n" \
	"        color = mix(vec3(0.0), color, fogfactor);\n" \
	"    }\n" \
	"    return min(color, vec3(1.0));\n" \
	"}\n" \
	/* [rc4l] Coloured fog, laid over the finished fragment. */ \
	"vec3 fuaColouredFog(vec3 frag, vec3 fogColor, float fogMode, float fogfactor) {\n" \
	"    return (fogMode < 0.0) ? mix(fogColor, frag, fogfactor) : frag;\n" \
	"}\n" \
	FUA_VIEW_FOG_GLSL

// [Doruk-Aksoy] features/view-fog: the player's view fog, the last step of every world fragment, from the scene constants' uFuaFog (colour, curve + 1, 0 off), uFuaFogShape (start, end, vertical scale, exp's k), uFuaFogCentre (centre, churn amplitude) and uFuaFogChurn (cells a unit, the wrapped clock, the sky's share, the share of the fog drawn or -1 for a skybox's pass), as ComputeFogConstants fills them.
#define FUA_VIEW_FOG_GLSL \
	/* [Doruk-Aksoy] A lattice point's value, an integer hash of its coordinates wrapped every 512 cells, since a sin hash tears on Vulkan. */ \
	"float fuaFogHash(vec3 c) {\n" \
	"    uvec3 q = uvec3(mod(c, 512.0));\n" \
	"    uint h = (q.x * 73856093u) ^ (q.y * 19349663u) ^ (q.z * 83492791u);\n" \
	"    h ^= h >> 13u;\n" \
	"    h *= 1540483477u;\n" \
	"    h ^= h >> 15u;\n" \
	"    return float(h & 65535u) / 65535.0;\n" \
	"}\n" \
	"float fuaFogNoise(vec3 p) {\n" \
	"    vec3 i = floor(p);\n" \
	"    vec3 f = fract(p);\n" \
	"    f = f * f * (3.0 - 2.0 * f);\n" \
	"    float x00 = mix(fuaFogHash(i), fuaFogHash(i + vec3(1.0, 0.0, 0.0)), f.x);\n" \
	"    float x10 = mix(fuaFogHash(i + vec3(0.0, 1.0, 0.0)), fuaFogHash(i + vec3(1.0, 1.0, 0.0)), f.x);\n" \
	"    float x01 = mix(fuaFogHash(i + vec3(0.0, 0.0, 1.0)), fuaFogHash(i + vec3(1.0, 0.0, 1.0)), f.x);\n" \
	"    float x11 = mix(fuaFogHash(i + vec3(0.0, 1.0, 1.0)), fuaFogHash(i + vec3(1.0, 1.0, 1.0)), f.x);\n" \
	"    return mix(mix(x00, x10, f.y), mix(x01, x11, f.y), f.z);\n" \
	"}\n" \
	/* [Doruk-Aksoy] ComputeFogAmount: none inside start, all past end, the curve between. */ \
	"float fuaViewFogCurve(float d) {\n" \
	"    float s = uFuaFogShape.x;\n" \
	"    float e = uFuaFogShape.y;\n" \
	"    if (d >= e) return 1.0;\n" \
	"    if (d <= s) return 0.0;\n" \
	"    float t = (d - s) / (e - s);\n" \
	/* [Doruk-Aksoy] Exp reaches 0.99 at end, scaled to land on 1 there without a step. */ \
	"    if (uFuaFog.w > 2.5) return (1.0 - exp2(-uFuaFogShape.w * (d - s))) / 0.99;\n" \
	"    if (uFuaFog.w > 1.5) return t;\n" \
	"    return t * t * (3.0 - 2.0 * t);\n" \
	"}\n" \
	/* [Doruk-Aksoy] The fog at world position pos: the distance from the centre with its height scaled, plus two noise fields drifting apart so the edge boils in place. */ \
	"float fuaViewFogAmount(vec3 pos) {\n" \
	/* [Doruk-Aksoy] A skybox's pass: everything in it is as far as the sky. */ \
	"    if (uFuaFogChurn.w < 0.0) return uFuaFogChurn.z;\n" \
	"    vec3 d = pos - uFuaFogCentre.xyz;\n" \
	"    d.y *= uFuaFogShape.z;\n" \
	"    float dist = length(d);\n" \
	"    if (uFuaFogCentre.w > 0.0) {\n" \
	"        vec3 p = pos * uFuaFogChurn.x;\n" \
	"        float t = uFuaFogChurn.y;\n" \
	"        float n = 0.5 * (fuaFogNoise(p + vec3(t, 0.0, t)) + fuaFogNoise(p * 1.31 + vec3(17.0 - t, t + 17.0, 17.0)));\n" \
	"        dist += uFuaFogCentre.w * (n * 2.0 - 1.0);\n" \
	"    }\n" \
	/* [Doruk-Aksoy] Scaled by the share drawn, which a thin fade moves. */ \
	"    return fuaViewFogCurve(dist) * uFuaFogChurn.w;\n" \
	"}\n" \
	/* [Doruk-Aksoy] The scene is stored gamma-encoded, so the fog mixes in linear light between these, as light through real fog does. */ \
	"vec3 fuaFogLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }\n" \
	"vec3 fuaFogEncoded(vec3 c) { return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2)); }\n" \
	"vec3 fuaFogMix(vec3 c, vec3 to, float f) { return f >= 1.0 ? to : fuaFogEncoded(mix(fuaFogLinear(c), fuaFogLinear(to), f)); }\n" \
	/* [Doruk-Aksoy] A fragment fogged by its style (zx::viewfog::BlendStyle): 0 mixed toward the fog colour, 1 its contribution faded out, 2 a multiply faded to white, 3 a fuzz faded to its alpha; alpha kept, and untouched with no fog. */ \
	"vec4 fuaViewFogStyled(vec4 c, vec3 pos, int style) {\n" \
	"    if (uFuaFog.w == 0.0) return c;\n" \
	"    float f = fuaViewFogAmount(pos);\n" \
	"    if (f <= 0.0) return c;\n" \
	"    if (style == 1) return vec4(c.rgb * pow(1.0 - min(f, 1.0), 1.0 / 2.2), c.a);\n" \
	"    return vec4(fuaFogMix(c.rgb, style == 2 ? vec3(1.0) : style == 3 ? vec3(c.a) : uFuaFog.rgb, f), c.a);\n" \
	"}\n" \
	"vec3 fuaViewFog(vec3 c, vec3 pos) { return fuaViewFogStyled(vec4(c, 1.0), pos, 0).rgb; }\n" \
	/* [Doruk-Aksoy] The sky, infinitely far: the fog colour whenever there is fog, eased by ComputeSkyFogShare while a fade rolls in or out. */ \
	"vec4 fuaViewFogFar(vec4 c) { return uFuaFog.w == 0.0 || uFuaFogChurn.z <= 0.0 ? c : vec4(fuaFogMix(c.rgb, uFuaFog.rgb, uFuaFogChurn.z), c.a); }\n" \
	/* [Doruk-Aksoy] The style a piece's texFlags carry, as ComputeTexFlagsFogStyle reads them. */ \
	"int fuaFogStyleOf(int flags) {\n" \
	"    bool high = (flags & 65536) != 0;\n" \
	"    if ((flags & 8) != 0) return high ? 1 : 0;\n" \
	"    bool fade = (flags & 16384) != 0;\n" \
	"    return high ? (fade ? 3 : 2) : (fade ? 1 : 0);\n" \
	"}\n"

#endif // ZX_DGLIGHT_GLSL_H
