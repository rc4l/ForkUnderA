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
	"}\n"

#endif // ZX_DGLIGHT_GLSL_H
