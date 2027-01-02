// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The world pass's GLSL: the scene vertex shader and its fragment stages, included once by dgscene.cpp inside zx::hwrender where its pipelines are built.

#ifndef ZX_DGSCENE_GLSL_H
#define ZX_DGSCENE_GLSL_H

#include <string>

#include "features/hwrender/computation/materialslots_compute.h"   // [Doruk-Aksoy] FUA_LAYER_BINDINGS_MARKER

// [rc4l] kMainWalkSlot spelled for the scene shader, which reads one bit per walk for every subsector and sidedef, the level's WalkSlots of them an id (uOptions.y).
#define FUA_MAIN_WALK_SLOT_STR "0"
static_assert(zx::levelmesh::kMainWalkSlot == 0, "FUA_MAIN_WALK_SLOT_STR spells kMainWalkSlot");
// [rc4l] The texFlags values the shaders below test by number, held to ComputePieceTexFlags' layout.
static_assert(zx::hwrender::kTexFlagStencil == 1 && zx::hwrender::kTexFlagAlphaTest == 2 && zx::hwrender::kTexFlagHud == 4 &&
	zx::hwrender::kTexFlagLevel == 8 && zx::hwrender::kTexFlagInverse == 16 && zx::hwrender::kTexFlagColorBlend == 32 &&
	zx::hwrender::kTexFlagFogLayer == 64 && zx::hwrender::kTexFlagFogBoundary == 1024 && zx::hwrender::kTexFlagFogPass == 8192 &&
	zx::hwrender::kTexFlagNoMarks == 16384 &&
	zx::hwrender::kTexFlagFuzzShift == 7 && zx::hwrender::kTexFlagFuzzMask == 7 && zx::hwrender::kTexFlagCullShift == 11 &&
	zx::hwrender::kTexFlagCullMask == 3, "the scene shaders test texFlags by these values");
// [Doruk-Aksoy] ComputeHeldSlot, line for line: a slot past the material array reads slot 0 rather than past its descriptors.
#define FUA_HELD_SLOT_GLSL "int fuaHeldSlot(int s) { return uint(s) < uint(FUA_MAT_SLOTS) ? s : 0; }\n"

// [rc4l] The scene vertex shaders' common part: what they hand the fragment stages, and fuaSceneVertex, which places one vertex of a piece from its record, its position and its texture coordinate.
static const char *kSceneVSCommon =
	FUA_SCENE_CONSTANTS_GLSL
	// [rc4l] Everything constant across a piece, read once here instead of ridden in on every vertex.
	FUA_PIECEDATA_GLSL
	FUA_SECTORLIT_GLSL
	FUA_HELD_SLOT_GLSL
	"layout(location = 0) out vec2 vUV;\n"
	"layout(location = 1) out vec3 vColor;\n"
	"layout(location = 2) out vec3 vLightParm;\n"
	"layout(location = 3) out vec4 vFog;\n"
	"layout(location = 4) out vec4 vPixelPos;\n"
	"layout(location = 5) flat out int vLightIndex;\n"
	"layout(location = 6) out vec3 vNormal;\n"
	"layout(location = 7) flat out vec4 vPlane;\n"
	"layout(location = 8) flat out vec2 vWarp;\n"
	"layout(location = 9) flat out vec4 vFloodU;\n"
	"layout(location = 10) flat out vec4 vFloodV;\n"
	"layout(location = 11) flat out vec4 vActorLight;\n"
	"layout(location = 12) flat out int vBrightSlot;\n"
	"layout(location = 13) flat out int vLinkId;\n"
	"layout(location = 14) flat out float vPlain;\n"
	"layout(location = 15) flat out float vDesaturation;\n"
	"layout(location = 16) flat out float vHoleCut;\n"
	"layout(location = 17) flat out float vTexFlags;\n"
	"layout(location = 18) out vec3 vGlowDist;\n"
	"layout(location = 19) flat out vec4 vGlowTop;\n"
	"layout(location = 20) flat out vec4 vGlowBottom;\n"
	"layout(location = 21) flat out vec4 vTint;\n"
	"layout(location = 22) flat out vec3 vTintRange;\n"
	// [Doruk-Aksoy] A GLDEFS shader's program reads its ModelMatrix from these (ComputeUserProgramBlock), identity but on a model.
	"#ifdef FUA_USER_SHADER\n"
	"layout(location = 23) flat out vec4 vModel0;\n"
	"layout(location = 24) flat out vec4 vModel1;\n"
	"layout(location = 25) flat out vec4 vModel2;\n"
	"layout(location = 26) flat out vec4 vModel3;\n"
	"void fuaModelOut(mat4 m) { vModel0 = m[0]; vModel1 = m[1]; vModel2 = m[2]; vModel3 = m[3]; }\n"
	// [Doruk-Aksoy] The material's layer row (ComputeLayerRow), two slots a word, which the program's fuaLayerTexel samples.
	"layout(location = 27) flat out uvec4 vLayers0;\n"
	"layout(location = 28) flat out uvec4 vLayers1;\n"
	// [Doruk-Aksoy] The drawn actor's fua_Material uniform row plus one, 0 for none (ScenePieceData::actorRow).
	"layout(location = 29) flat out float vActorRow;\n"
	// [Doruk-Aksoy] Over a texture shader, the base's first FUA_ACTOR_LAYER_SHIFT Texture slots then the material's (ComputeOverlayActorLayers, entry for entry).
	"#ifdef FUA_ACTOR_LAYER_SHIFT\n"
	"uint fuaRowEntry(uvec4 v, int i) { uint w = v[i >> 1]; return (i & 1) == 0 ? (w & 65535u) : (w >> 16); }\n"
	"uvec4 fuaShiftLayers(uvec4 own, uvec4 actor) {\n"
	"    uvec4 o = uvec4(0u);\n"
	"    for (int i = 0; i < 8; i++) {\n"
	"        uint e = i < FUA_ACTOR_LAYER_SHIFT ? fuaRowEntry(own, i) : fuaRowEntry(actor, i - FUA_ACTOR_LAYER_SHIFT);\n"
	"        o[i >> 1] |= (i & 1) == 0 ? e : (e << 16);\n"
	"    }\n"
	"    return o;\n"
	"}\n"
	"#endif\n"
	"#endif\n"
	"layout(std430, binding = 10) readonly buffer StackVis { uint stackVis[]; } StackVisIn;\n"
	"layout(std430, binding = 11) readonly buffer SlotRemap { uint slotRemap[]; } SlotRemapIn;\n"
	// [rc4l] ComputeStackVisible, line for line: whether walk slot's walk drew id this frame.
	"bool fuaWalked(int id, int slot) {\n"
	"    int bit = id * int(uOptions.y + 0.5) + slot;\n"
	"    return (StackVisIn.stackVis[bit >> 5] & (1u << uint(bit & 31))) != 0u;\n"
	"}\n"
	// [Doruk-Aksoy] ComputeAtlasModelUV, step for step: a model surface's UV moved onto its atlas rectangle, user.yzw holding the page size (0 for none), x and y, then w and h (each a * 4096 + b).
	"vec2 fuaAtlasUV(PieceData pd, vec2 uv) {\n"
	"    if (pd.user.y < 0.5) return uv;\n"
	"    float x = floor(pd.user.z / 4096.0), w = floor(pd.user.w / 4096.0);\n"
	"    vec2 at = vec2(x, pd.user.z - x * 4096.0), size = vec2(w, pd.user.w - w * 4096.0);\n"
	"    return (at + uv * size) / pd.user.y;\n"
	"}\n"
	"void fuaSceneVertex(PieceData pd, vec3 aPos, vec2 aUV) {\n"
	"#ifdef FUA_USER_SHADER\n"
	"    fuaModelOut(mat4(1.0));\n"
	"#endif\n"
	"    pd = fuaSectorLit(pd);\n"
	"    vWarp = vec2(pd.fogColor.w, pd.normal.w);\n"
	"    vFloodU = pd.floodU;\n"
	"    vFloodV = pd.floodV;\n"
	"    vActorLight = pd.actorLight;\n"
	"    vBrightSlot = fuaHeldSlot(int(pd.bright.x + 0.5));\n"
	// [rc4l] bright.z marks a baked piece on an animated texture, whose slots SlotRemap turns into those of the frame showing.
	"    if (pd.bright.z > 0.5) vBrightSlot = fuaHeldSlot(int(SlotRemapIn.slotRemap[vBrightSlot]));\n"
	// [rc4l] The piece's subsector or sidedef as GL's light links name it (bright.y is PieceStackId plus one), or -1 for a sprite or model.
	"    vLinkId = int(pd.bright.y + 0.5) - 1;\n"
	"    vPlain = pd.bright.w;\n"
	"    vDesaturation = pd.extra.x;\n"
	"    vTexFlags = pd.extra.w;\n"
	// [rc4l] main.vp's glow distances, below the ceiling and above the floor the glow is measured from, the mesh's (x, height, y) being GL's world coordinate.
	"    vTint = pd.tint;\n"
	"    vTintRange = pd.tintRange.xyz;\n"
	"    vGlowTop = pd.glowTop;\n"
	"    vGlowBottom = pd.glowBottom;\n"
	"    vec2 glowDist = vec2(-((pd.glowTopPlane.w + pd.glowTopPlane.x * aPos.x + pd.glowTopPlane.y * aPos.z) * pd.glowTopPlane.z) - aPos.y,\n"
	"                         aPos.y + ((pd.glowBottomPlane.w + pd.glowBottomPlane.x * aPos.x + pd.glowBottomPlane.y * aPos.z) * pd.glowBottomPlane.z));\n"
	"    vGlowDist = vec3(glowDist, 0.0);\n"
	// [Doruk-Aksoy] ComputeGradientFraction, line for line, only for a gradient (tint -2): main.vp's gradientdist.z at each corner from the planes BakeWallColors put in the flood terms (ComputePlaneHeightTerms).
	"    if (pd.tint.a < -1.5) {\n"
	"        vec3 at = vec3(aPos.x, aPos.z, 1.0);\n"
	"        float below = dot(pd.floodU.xyz, at) - aPos.y, span = below + aPos.y - dot(pd.floodV.xyz, at);\n"
	"        vGlowDist.z = clamp(span > 0.0 ? below / span : 0.0, 0.0, 1.0);\n"
	"    }\n"
	"    vec4 clip = uMVP * vec4(aPos, 1.0);\n"
	// [rc4l] A stacked view draws only what GL's walk through it drew, subsector for a flat and sidedef for a wall (ComputeMarkStackVisible); any other piece's triangle goes off screen whole.
	"    int stackSlot = int(uFrame.y + 0.5) - 1;\n"
	"    int stackId = int(pd.bright.y + 0.5) - 1;\n"
	// [rc4l] With the player's sky holes in uFrame.z, a piece the player's walk did not draw is one a hole may drop (fuaBehindSkyHole); a sprite or model GL drew is never one.
	"    vHoleCut = (uFrame.z > 0.5 && stackId >= 0 && !fuaWalked(stackId, " FUA_MAIN_WALK_SLOT_STR ")) ? 1.0 : 0.0;\n"
	"    if (stackSlot >= 0) {\n"
	"        bool unseen = stackId >= 0 && !fuaWalked(stackId, stackSlot);\n"
	// [rc4l] GL draws a surface only from its front, a floor from above and a ceiling from below, and a stacked view's eye sits under every rooftop it looks up at.
	"        if (unseen || dot(pd.normal.xyz, uCameraPos.xyz - aPos) < -0.01) clip = vec4(2.0, 2.0, 2.0, 1.0);\n"
	"    }\n"
	// [rc4l] A HUD model's surface (texFlags 4) at the near end of the depth range, kept in order among its own, so the world never covers it.
	"    if ((int(pd.extra.w + 0.5) & 4) != 0) clip.z *= 0.0001;\n"
	"    gl_Position = clip;\n"
	// [rc4l] extra.yz is the piece's scroll since the bake, so a scroller moves the texture without new vertices.
	"    vUV = aUV + pd.extra.yz;\n"
	"    vColor = pd.colorLight.rgb;\n"
	// softLight, fogDensity, alpha -- the three the fragment shader reads as vLightParm.
	"    vLightParm = vec3(pd.colorLight.w, pd.fogAlphaMat.x, pd.fogAlphaMat.y);\n"
	"    vFog = vec4(pd.fogColor.rgb, pd.fogAlphaMat.z);\n"
	// [rc4l] main.vp keeps pixelpos as (world xyz, view depth). The view depth is what the plane
	// fog mode measures along, and clip.w IS that depth for a standard perspective matrix -- the
	// projection's -1 in the w row copies eye-space -z straight through.
	"    vPixelPos = vec4(aPos, clip.w);\n"
	"    vLightIndex = fuaHeldSlot(int(pd.fogAlphaMat.w));\n"
	"    if (pd.bright.z > 0.5) vLightIndex = fuaHeldSlot(int(SlotRemapIn.slotRemap[vLightIndex]));\n"
	// [Doruk-Aksoy] The rows sit after the remap entries in the same buffer, a row per material slot (ComputeLayerRowWord).
	"#ifdef FUA_USER_SHADER\n"
	"    uint row = " FUA_LAYER_ROWS_STR " + uint(max(vLightIndex, 0)) * 8u;\n"
	"    vLayers0 = uvec4(SlotRemapIn.slotRemap[row], SlotRemapIn.slotRemap[row + 1u], SlotRemapIn.slotRemap[row + 2u], SlotRemapIn.slotRemap[row + 3u]);\n"
	"    vLayers1 = uvec4(SlotRemapIn.slotRemap[row + 4u], SlotRemapIn.slotRemap[row + 5u], SlotRemapIn.slotRemap[row + 6u], SlotRemapIn.slotRemap[row + 7u]);\n"
	// [Doruk-Aksoy] A fua_Material's Texture layers are its own, from its row past the slots' (ComputeActorLayerRowDefine), never the drawn texture's.
	"#ifdef FUA_ACTOR_LAYER_ROW\n"
	"    uvec4 fuaActorLayers = uvec4(SlotRemapIn.slotRemap[FUA_ACTOR_LAYER_ROW], SlotRemapIn.slotRemap[FUA_ACTOR_LAYER_ROW + 1u], SlotRemapIn.slotRemap[FUA_ACTOR_LAYER_ROW + 2u], SlotRemapIn.slotRemap[FUA_ACTOR_LAYER_ROW + 3u]);\n"
	"#ifdef FUA_ACTOR_LAYER_SHIFT\n"
	"    vLayers1 = fuaShiftLayers(vLayers1, fuaActorLayers);\n"
	"#else\n"
	"    vLayers1 = fuaActorLayers;\n"
	"#endif\n"
	"#endif\n"
	"    vActorRow = pd.user.x;\n"
	"#endif\n"
	"    vNormal = pd.normal.xyz;\n"
	// [rc4l] The surface PLANE, flat: its normal and its distance from the origin.
	//
	// Whether a light reaches a surface is a property of the SURFACE, not of the fragment -- one
	// answer for the whole face. Asking it per fragment means asking it of an interpolated
	// position, and the rasteriser returns a world height on a flat floor that wobbles in the last
	// thousandth of a unit. That is harmless until a light sits exactly ON the plane it lights, and
	// then the wobble is the entire answer: the test flips from fragment to fragment and the floor
	// comes out in hard horizontal stripes of lit and unlit. Freedoom MAP01 has such a light at the
	// map start -- a green one at z 8.0 on a floor at 8.0 -- which is how this was found.
	//
	// Interpolating nothing removes the wobble rather than hiding it under a tolerance: every
	// vertex of a planar face gives the same dot(n, p), so the flat value is that number exactly and
	// the test is identical across the face however far away or however oblique it is.
	"    vPlane = vec4(pd.normal.xyz, dot(pd.normal.xyz, aPos));\n"
	"}\n";

// [rc4l] The level's vertex shader, each vertex its own position, texture coordinate and piece.
static const std::string kSceneVS = std::string(
	"#version 450\n"
	"layout(location = 0) in vec3 inPos;\n"
	"layout(location = 1) in vec2 inUV;\n"
	"layout(location = 2) in float inPiece;\n") + kSceneVSCommon +
	// [Doruk-Aksoy] A lifted flat's or wall's entry, named by its record's user.y plus one, moves its baked vertices from the span they were baked over to the span now and its v with them, as ComputeLiftedY and ComputeLiftedV do.
	"layout(std430, binding = 16) readonly buffer Lifts { float l[]; } LiftsIn;\n"
	"void main() {\n"
	"    PieceData pd = PiecesIn.pieces[int(inPiece + 0.5)];\n"
	"    vec3 p = inPos;\n"
	"    vec2 uv = inUV;\n"
	"    int f = (int(pd.user.y + 0.5) - 1) * 6;\n"
	"    if (f >= 0 && f + 5 < int(LiftsIn.l.length())) {\n"
	"        float bb = LiftsIn.l[f], bt = LiftsIn.l[f + 1], nb = LiftsIn.l[f + 2], nt = LiftsIn.l[f + 3];\n"
	"        float span = bt - bb, y = p.y;\n"
	"        if (nb != bb || nt != bt) p.y = span <= 0.0 ? nb + (y - bb) : (y >= bt ? nt : (y <= bb ? nb : nb + (y - bb) * ((nt - nb) / span)));\n"
	// [Doruk-Aksoy] Outside that test, since a lift with neither of its wall's edges in view moves only the texture.
	"        uv.y += LiftsIn.l[f + 4] - LiftsIn.l[f + 5] * (p.y - y);\n"
	"    }\n"
	"    fuaSceneVertex(pd, p, uv);\n"
	"}\n";

// [rc4l] The dynamic stream's vertex shader: each vertex a 32-bit reference, to a corner of a packed sprite (ComputeSpritePack) or to a general vertex, both in the frame's dynamic words (ComputeSpriteRef, ComputeGeneralRef).
static const std::string kDynamicVS = std::string(
	"#version 450\n"
	"layout(location = 0) in uint aRef;\n"
	// [Doruk-Aksoy] Direct3D's vertex id starts at 0 in each draw, so the draw's first vertex comes as an instance attribute, FirstInstanceLocation indexing a buffer of 0, 1, 2...
	"#ifdef FUA_VERTEX_ID_FROM_ZERO\n"
	"layout(location = 1) in uint aFirst;\n"
	"#define FUA_VERTEX_ID (uint(gl_VertexIndex) + aFirst)\n"
	"#else\n"
	"#define FUA_VERTEX_ID uint(gl_VertexIndex)\n"
	"#endif\n") + kSceneVSCommon +
	"layout(std430, binding = 12) readonly buffer DynData { uint words[]; } DynDataIn;\n"
	"float fuaWordF(uint i) { return uintBitsToFloat(DynDataIn.words[i]); }\n"
	"float fuaByte(uint w, int at) { return float((w >> uint(at)) & 255u) / 255.0; }\n"
	// [Doruk-Aksoy] Model geometry resident for the GPU model surfaces (dgmodelgeo.cpp), and both buffers' words held inside them, as ComputeModelCorner holds them.
	"layout(std430, binding = 15) readonly buffer ModelGeo { uint words[]; } ModelGeoIn;\n"
	"uint fuaDynHeld(uint i) { return DynDataIn.words[min(i, uint(DynDataIn.words.length()) - 1u)]; }\n"
	"uint fuaGeoHeld(uint i) { return ModelGeoIn.words[min(i, uint(ModelGeoIn.words.length()) - 1u)]; }\n"
	"float fuaDynHeldF(uint i) { return uintBitsToFloat(fuaDynHeld(i)); }\n"
	"float fuaGeoHeldF(uint i) { return uintBitsToFloat(fuaGeoHeld(i)); }\n"
	// [Doruk-Aksoy] ComputeUnpackNormal: a packed 10:10:10 normal read as signed normalized, each component held to -1.
	"vec3 fuaUnpackNormal(uint p) {\n"
	"    return max(vec3(float(int(p << 22) >> 22), float(int(p << 12) >> 22), float(int(p << 2) >> 22)) / 511.0, vec3(-1.0));\n"
	"}\n"
	// [Doruk-Aksoy] ComputeModelCornerNormal: the blended normal turned by the inverse transpose of the model's 3x3, whose columns are the cross products of the 3x3's over its determinant (no inverse(), which WGSL lacks), none where either is degenerate.
	"vec3 fuaModelNormal(mat4 mm, vec3 n) {\n"
	"    vec3 a = mm[0].xyz, b = mm[1].xyz, c = mm[2].xyz;\n"
	"    vec3 bc = cross(b, c);\n"
	"    float det = dot(a, bc);\n"
	"    if (dot(n, n) < 1e-12 || abs(det) < 1e-12) return vec3(0.0);\n"
	"    return normalize(sign(det) * (n.x * bc + n.y * cross(c, a) + n.z * cross(a, b)));\n"
	"}\n"
	"void main() {\n"
	// [Doruk-Aksoy] ComputeModelCorner, word for word: a model surface's corner gl_VertexIndex less its run's first, its two keyframes blended and placed by its matrix.
	"    if ((aRef & 0xC0000000u) == 0x40000000u) {\n"
	"        uint r = aRef & 0x3fffffffu;\n"
	"        uint i = FUA_VERTEX_ID - fuaDynHeld(r);\n"
	"        uint idx = fuaDynHeld(r + 5u);\n"
	"        uint vi = (idx & 0x80000000u) != 0u ? (idx & 0x7fffffffu) + i : fuaGeoHeld(idx + i);\n"
	"        uint a = fuaDynHeld(r + 2u) + vi * 6u, b = fuaDynHeld(r + 3u) + vi * 6u;\n"
	"        float t = fuaDynHeldF(r + 4u);\n"
	"        vec3 pa = vec3(fuaGeoHeldF(a), fuaGeoHeldF(a + 1u), fuaGeoHeldF(a + 2u));\n"
	"        vec3 p = pa + (vec3(fuaGeoHeldF(b), fuaGeoHeldF(b + 1u), fuaGeoHeldF(b + 2u)) - pa) * t;\n"
	"        uint mw = fuaDynHeld(r + 6u);\n"
	"        mat4 mm = mat4(fuaDynHeldF(mw), fuaDynHeldF(mw + 1u), fuaDynHeldF(mw + 2u), fuaDynHeldF(mw + 3u), fuaDynHeldF(mw + 4u), fuaDynHeldF(mw + 5u), fuaDynHeldF(mw + 6u), fuaDynHeldF(mw + 7u),\n"
	"                       fuaDynHeldF(mw + 8u), fuaDynHeldF(mw + 9u), fuaDynHeldF(mw + 10u), fuaDynHeldF(mw + 11u), fuaDynHeldF(mw + 12u), fuaDynHeldF(mw + 13u), fuaDynHeldF(mw + 14u), fuaDynHeldF(mw + 15u));\n"
	"        PieceData mpd = PiecesIn.pieces[int(fuaDynHeld(r + 1u))];\n"
	"        fuaSceneVertex(mpd, (mm * vec4(p, 1.0)).xyz, fuaAtlasUV(mpd, vec2(fuaGeoHeldF(a + 3u), fuaGeoHeldF(a + 4u))));\n"
	// [Doruk-Aksoy] uzdoom@62afe5f0 main.vp's vWorldNormal, smooth across the triangle, which a per-pixel model's lights and a GLDEFS shader read.
	"        vec3 na = fuaUnpackNormal(fuaGeoHeld(a + 5u));\n"
	"        vNormal = fuaModelNormal(mm, na + (fuaUnpackNormal(fuaGeoHeld(b + 5u)) - na) * t);\n"
	"#ifdef FUA_USER_SHADER\n"
	"        if (mpd.tintRange.w > 0.5) fuaModelOut(mm);\n"
	"#endif\n"
	"        return;\n"
	"    }\n"
	"    if ((aRef & 0x80000000u) == 0u) {\n"
	"        uint b = aRef * 6u;\n"
	"        PieceData gpd = PiecesIn.pieces[int(fuaWordF(b + 5u) + 0.5)];\n"
	"        fuaSceneVertex(gpd, vec3(fuaWordF(b), fuaWordF(b + 1u), fuaWordF(b + 2u)), vec2(fuaWordF(b + 3u), fuaWordF(b + 4u)));\n"
	// [Doruk-Aksoy] A model's matrix sits in the words its record names in tintRange.w, plus one (ComputeModelMatrixWord).
	"#ifdef FUA_USER_SHADER\n"
	"        if (gpd.tintRange.w > 0.5) {\n"
	"            uint m = uint(gpd.tintRange.w + 0.5) - 1u;\n"
	"            fuaModelOut(mat4(fuaWordF(m), fuaWordF(m + 1u), fuaWordF(m + 2u), fuaWordF(m + 3u), fuaWordF(m + 4u), fuaWordF(m + 5u), fuaWordF(m + 6u), fuaWordF(m + 7u),\n"
	"                             fuaWordF(m + 8u), fuaWordF(m + 9u), fuaWordF(m + 10u), fuaWordF(m + 11u), fuaWordF(m + 12u), fuaWordF(m + 13u), fuaWordF(m + 14u), fuaWordF(m + 15u)));\n"
	"        }\n"
	"#endif\n"
	"        return;\n"
	"    }\n"
	// [rc4l] ComputeSpriteUnpack, word for word.
	"    uint base = aRef & 0x7ffffffcu;\n"
	"    uint corner = aRef & 3u;\n"
	"    uint w16 = DynDataIn.words[base + 16u], w17 = DynDataIn.words[base + 17u], w18 = DynDataIn.words[base + 18u], w19 = DynDataIn.words[base + 19u];\n"
	"    uint sel = (w16 >> 24) >> (2u * corner);\n"
	"    vec3 pos = vec3(fuaWordF(base + corner * 4u), fuaWordF(base + corner * 4u + 1u), fuaWordF(base + corner * 4u + 2u));\n"
	// [Doruk-Aksoy] A moving face sprite turned from the tic's view to this frame's and slid back along the tic's move by the part of it not yet shown.
	"    uint motionFlags = DynDataIn.words[base + 27u];\n"
	"    if (motionFlags != 0u) {\n"
	"        vec2 c = vec2(fuaWordF(base + 28u), fuaWordF(base + 29u));\n"
	"        vec2 perpTic = vec2(fuaWordF(base + 30u), fuaWordF(base + 31u));\n"
	"        vec3 slide = vec3(fuaWordF(base + 32u), fuaWordF(base + 33u), fuaWordF(base + 34u)) * (1.0 - uOptions.z);\n"
	"        vec2 perp = uShadeFog.zw;\n"
	// [Doruk-Aksoy] A face-camera sprite's width turned about its middle square to the bearing from uCameraPos to where the middle is drawn, as ComputeSpriteMotionCorners turns it.
	"        if ((motionFlags & 4u) != 0u) {\n"
	"            vec2 m0 = vec2(0.0);\n"
	"            for (uint k = 0u; k < 4u; k++) m0 += vec2(fuaWordF(base + k * 4u), fuaWordF(base + k * 4u + 2u));\n"
	"            m0 *= 0.25;\n"
	"            float tm = dot(m0 - c, perpTic);\n"
	"            vec2 rel = c + uShadeFog.zw * tm - slide.xz - uCameraPos.xz;\n"
	"            float l = length(rel);\n"
	"            perp = l > 0.0 ? vec2(-rel.y, rel.x) / l : vec2(0.0, 1.0);\n"
	"            pos.xz = c + uShadeFog.zw * tm + perp * (dot(pos.xz - c, perpTic) - tm);\n"
	"        } else {\n"
	"            pos.xz = c + uShadeFog.zw * dot(pos.xz - c, perpTic);\n"
	"        }\n"
	"        pos -= slide;\n"
	// [Doruk-Aksoy] An XY billboard turned about its middle by -pitch round its width (the view's perpendicular, or the faced one), as ComputeSpriteCorners turns it (Rodrigues, the same matrix), its height stretched by uFixedRange.w for the turn and back after.
	"        if ((motionFlags & 2u) != 0u) {\n"
	"            vec3 mid = vec3(0.0);\n"
	"            for (uint k = 0u; k < 4u; k++) mid += vec3(fuaWordF(base + k * 4u), fuaWordF(base + k * 4u + 1u), fuaWordF(base + k * 4u + 2u));\n"
	"            mid *= 0.25;\n"
	"            mid.xz = c + uShadeFog.zw * dot(mid.xz - c, perpTic);\n"
	"            mid -= slide;\n"
	"            vec3 axis = vec3(perp.x, 0.0, perp.y);\n"
	"            float ang = radians(-uOptions.w), cs = cos(ang), sn = sin(ang);\n"
	"            vec3 v = pos - mid;\n"
	"            v.y *= uFixedRange.w;\n"
	"            vec3 tv = v * cs + cross(axis, v) * sn + axis * dot(axis, v) * (1.0 - cs);\n"
	"            tv.y /= uFixedRange.w;\n"
	"            pos = mid + tv;\n"
	"        }\n"
	"    }\n"
	"    vec2 uv = vec2(fuaWordF(base + ((sel & 1u) != 0u ? 7u : 3u)), fuaWordF(base + ((sel & 2u) != 0u ? 15u : 11u)));\n"
	"    PieceData pd;\n"
	"    pd.colorLight = vec4(fuaByte(w16, 0), fuaByte(w16, 8), fuaByte(w16, 16), fuaWordF(base + 20u));\n"
	"    pd.fogAlphaMat = vec4(fuaWordF(base + 21u), fuaWordF(base + 22u), float(bitfieldExtract(int(w17), 24, 8)), float(w18 & 65535u));\n"
	"    pd.fogColor = vec4(fuaByte(w17, 0), fuaByte(w17, 8), fuaByte(w17, 16), 0.0);\n"
	"    pd.normal = vec4(0.0, 0.0, 0.0, 1.0);\n"
	"    pd.floodU = vec4(0.0);\n"
	"    pd.floodV = vec4(0.0);\n"
	"    pd.actorLight = vec4(fuaWordF(base + 24u), fuaWordF(base + 25u), fuaWordF(base + 26u), float((w19 >> 16) & 1u));\n"
	"    pd.bright = vec4(float(w18 >> 16), 0.0, 0.0, 0.0);\n"
	"    pd.glowTop = vec4(0.0);\n"
	"    pd.glowBottom = vec4(0.0);\n"
	"    pd.glowTopPlane = vec4(0.0);\n"
	"    pd.glowBottomPlane = vec4(0.0);\n"
	"    pd.tint = vec4(0.0);\n"
	"    pd.tintRange = vec4(0.0);\n"
	"    pd.extra = vec4(fuaWordF(base + 23u), 0.0, 0.0, float(w19 & 65535u));\n"
	"    pd.user = vec4(0.0);\n"
	"    fuaSceneVertex(pd, pos, uv);\n"
	"}\n";

// [Doruk-Aksoy] main.fp's getLightColor in pieces, as text that fuaShadeEx and fuaProcessLight each inline into one function of their own: passing a struct between functions cost unoptimized SPIR-V about 0.05 ms a frame on Sunder MAP11.
// [rc4l] A flooded gap is lit and fogged where the plane it shows is, as DrawFloodedPlane's own polygon would be, and takes no dynamic light.
#define FUA_SURFACE_AT_GLSL \
	"    vec4 surfPos = vPixelPos;\n" \
	"    float surfDepth = gl_FragCoord.z;\n" \
	"    vec4 fq = fuaFloodPoint();\n" \
	"    if (fq.w > 0.5) { vec4 fc = uMVP * vec4(fq.xyz, 1.0); surfPos = vec4(fq.xyz, fc.w); surfDepth = fc.z / fc.w; wantDynLight = false; }\n" \
	"    float fogMode = vFog.a;\n" \
	"    float fogfactor = fuaFogFactor(fogMode, vLightParm.y, surfPos, uCameraPos.xyz);\n"

// [Doruk-Aksoy] What GL never draws, dropped before anything is lit.
#define FUA_CLIP_SURFACE_GLSL \
	/* [rc4l] Mirror clipping. Everything on the far side of the mirror plane is behind the glass and
	   must not appear in the reflection -- without this the wall the mirror hangs on renders first
	   from the reflected camera and fills the whole reflection. w == 0 means no mirror is active. */ \
	FUA_MIRROR_CLIP_GLSL("vPixelPos.xyz") \
	/* [rc4l] What GL's walk never drew behind a sky hole is GL's sky there, which the frame painted first. */ \
	"    if (fuaBehindSkyHole()) discard;\n" \
	/* [Doruk-Aksoy] A flooded gap whose plane is on the eye's own side is left open, as PrepareLowerGap and PrepareUpperGap flood nothing there; ComputeFloodGapOpen is the tested twin. */ \
	"    if (vFloodV.w > 0.5 && fq.w < 0.5) discard;\n" \
	/* [rc4l] A model GL culls (texFlags 2048 with its front faces clockwise, 4096 counter-clockwise) loses the faces GL loses; the test follows the view, so a mirror culls what GL's mirror culls. */ \
	"    int fuaCull = (int(vTexFlags + 0.5) >> 11) & 3;\n" \
	"    if (fuaCull != 0 && gl_FrontFacing != (fuaCull == 1)) discard;\n"

// [Doruk-Aksoy] The sector's light at the surface with its glow, into `color`.
#define FUA_SECTOR_LIGHT_UP_GLSL \
	"    vec3 color = fuaSectorLight(vColor, vLightParm.x, fogMode, fogfactor, surfPos, uCameraPos.xyz);\n" \
	/* [rc4l] main.fp's glowing walls (wallglow_compute): a glowing flat's colour added to the light, fading over its height from the plane. */ \
	"    if (vGlowTop.w > 0.0 && vGlowDist.x < vGlowTop.w) color += fuaDesaturate(vGlowTop.rgb * (1.0 - vGlowDist.x / vGlowTop.w));\n" \
	"    if (vGlowBottom.w > 0.0 && vGlowDist.y < vGlowBottom.w) color += fuaDesaturate(vGlowBottom.rgb * (1.0 - vGlowDist.y / vGlowBottom.w));\n" \
	"    color = min(color, vec3(1.0));\n"

// [Doruk-Aksoy] The brightmap added to `color`.
#define FUA_BRIGHTMAP_LIGHT_GLSL \
	/* Dynamic lights add to the light COLOUR before the texture is modulated, exactly as
	   getLightColor does -- adding after would light the black parts of a texture too. */ \
	/* [rc4l] Brightmaps add to the LIGHT, not to the finished fragment.
	   main.fp calls ProcessLight(color) while `color` is still the light colour -- the texel is
	   multiplied in afterwards -- so a white brightmap texel means "light this texel fully", and the
	   surface keeps its own colour. Adding the same white to texel * color instead means "make this
	   texel white", and a lava floor came out as a washed-out pink slab: luminance 41 -> 162 at the
	   same camera. Right value, right texture, wrong point in the pipeline. */ \
	/* [rc4l] Under bindless the brightmap is the array's at its own slot, as the texel is, since one binding cannot carry every material's. */ \
	"    vec2 bmUV = fuaFloodUV(vUV);\n" \
	"#ifdef FUA_BINDLESS\n" \
	"    vec3 bm = (uSkyColor.w > 0.5 && vLightIndex > 0) ? (vBrightSlot > 0 ? texture(sampler2D(uMaterials[nonuniformEXT(vBrightSlot)], uMaterials_sampler), bmUV).rgb : vec3(0.0)) : texture(sampler2D(uBrightmap, uBrightmap_sampler), bmUV).rgb;\n" \
	"#else\n" \
	"    vec3 bm = texture(sampler2D(uBrightmap, uBrightmap_sampler), bmUV).rgb;\n" \
	"#endif\n" \
	"    color = min(color + fuaDesaturate(bm), vec3(1.0));\n"

// [Doruk-Aksoy] The actor's or the per-light dynamic light added to `color`, when `wantDynLight`.
#define FUA_DYN_LIGHT_UP_GLSL \
	/* [rc4l] Dynamic lights are optional, because a SHADED DECAL must not take them.
	   Its colour is its own -- a scorch mark is black -- and that colour arrives folded into the
	   vertex light, so a black decal has vColor 0 and the dynamic light term is then the ONLY thing
	   left in it. Firing a weapon lit every burn mark in the room with the muzzle flash's colour.
	   GL never has this problem: it applies the decal's colour as an OBJECT COLOUR that multiplies
	   the finished fragment, and zero times anything is still zero. */ \
	/* [rc4l] A sprite or model takes the light GL worked out for its actor, added after the sector light as main.fp adds uDynLightColor, and never the per-light loop. */ \
	/* [Doruk-Aksoy] ...but a per-pixel model (marker 2, ComputeActorLightWords) takes fuaDynLight's loop over its own lights. */ \
	"    if (vActorLight.w > 0.5 && vActorLight.w < 1.5) { if (wantDynLight) color = clamp(color + vActorLight.rgb, 0.0, 1.4); }\n" \
	"    else if (wantDynLight) color = fuaDynLight(color);\n"

// [Doruk-Aksoy] A layer's slot out of the row the vertex stage passed (two a word, low half first), and UZDoom's glossiness and specular level from the row's spare half (ComputeSpecularWord), its defaults where unset.
#define FUA_LAYER_SLOT_GLSL \
	"int fuaLayerSlot(int layer) {\n" \
	"#ifdef FUA_LAYER_BINDINGS\n" \
	"    uvec4 v = layer < 8 ? uLayerRow0 : uLayerRow1;\n" \
	"#else\n" \
	"    uvec4 v = layer < 8 ? vLayers0 : vLayers1;\n" \
	"#endif\n" \
	"    uint w = v[(layer & 7) >> 1];\n" \
	"    return int((layer & 1) == 0 ? (w & 65535u) : (w >> 16));\n" \
	"}\n" \
	"vec2 fuaSpecularMaterial() {\n" \
	"    int w = fuaLayerSlot(7);\n" \
	"    int g = w & 255, l = w >> 8;\n" \
	"    return vec2(g > 0 ? float(g - 1) : 10.0, l > 0 ? float(l - 1) / 100.0 : 0.1);\n" \
	"}\n"

// [Doruk-Aksoy] What a GLDEFS program reads beside its texel, after fuaTexel: UZDoom's Material, a material's layers (black where it has none), its brightmap, its specular settings, UZDoom's normal map, and the light hook its program defines.
#define FUA_MATERIAL_GLSL \
	"#ifdef FUA_USER_SHADER\n" \
	"layout(location = 27) flat in uvec4 vLayers0;\n" \
	"layout(location = 28) flat in uvec4 vLayers1;\n" \
	"layout(location = 29) flat in float vActorRow;\n" \
	FUA_MATERIAL_STRUCT_GLSL \
	FUA_LAYER_SLOT_GLSL \
	FUA_HELD_SLOT_GLSL \
	"vec4 fuaLayerTexel(int layer, vec2 uv) {\n" \
	"#ifdef FUA_BINDLESS\n" \
	"    int slot = fuaHeldSlot(fuaLayerSlot(layer));\n" \
	"    if (uSkyColor.w > 0.5 && slot > 0) return texture(sampler2D(uMaterials[nonuniformEXT(slot)], uMaterials_sampler), fuaFloodUV(uv));\n" \
	"#elif defined(FUA_LAYER_BINDINGS)\n" \
	"    if (fuaLayerSlot(layer) > 0) return fuaLayerSample(layer, fuaFloodUV(uv));\n" \
	"#endif\n" \
	"    return vec4(0.0);\n" \
	"}\n" \
	/* [Doruk-Aksoy] A layer's size and one texel, -3 the surface's own texture and -1 its brightmap, a missing one 1x1 and black. */ \
	"#ifdef FUA_BINDLESS\n" \
	"int fuaBindlessSlot(int layer) {\n" \
	"    if (uSkyColor.w <= 0.5 || vLightIndex <= 0) return -1;\n" \
	"    return layer == -3 ? vLightIndex : layer == -1 ? vBrightSlot : fuaHeldSlot(fuaLayerSlot(layer));\n" \
	"}\n" \
	"#endif\n" \
	"ivec2 fuaLayerSize(int layer, int lod) {\n" \
	"#ifdef FUA_BINDLESS\n" \
	"    int slot = fuaBindlessSlot(layer);\n" \
	"    if (slot > 0) return textureSize(sampler2D(uMaterials[nonuniformEXT(slot)], uMaterials_sampler), lod);\n" \
	"    if (slot == 0) return ivec2(1);\n" \
	"#elif defined(FUA_LAYER_BINDINGS)\n" \
	"    if (layer >= 0) return fuaLayerSlot(layer) > 0 ? fuaLayerSizeOf(layer, lod) : ivec2(1);\n" \
	"#endif\n" \
	"    if (layer == -3) return textureSize(sampler2D(uTex, uTex_sampler), lod);\n" \
	"    if (layer == -1) return textureSize(sampler2D(uBrightmap, uBrightmap_sampler), lod);\n" \
	"    return ivec2(1);\n" \
	"}\n" \
	"vec4 fuaLayerFetch(int layer, ivec2 p, int lod) {\n" \
	"#ifdef FUA_BINDLESS\n" \
	"    int slot = fuaBindlessSlot(layer);\n" \
	"    if (slot > 0) return texelFetch(sampler2D(uMaterials[nonuniformEXT(slot)], uMaterials_sampler), p, lod);\n" \
	"    if (slot == 0) return vec4(0.0);\n" \
	"#elif defined(FUA_LAYER_BINDINGS)\n" \
	"    if (layer >= 0) return fuaLayerSlot(layer) > 0 ? fuaLayerFetchOf(layer, p, lod) : vec4(0.0);\n" \
	"#endif\n" \
	"    if (layer == -3) return texelFetch(sampler2D(uTex, uTex_sampler), p, lod);\n" \
	"    if (layer == -1) return texelFetch(sampler2D(uBrightmap, uBrightmap_sampler), p, lod);\n" \
	"    return vec4(0.0);\n" \
	"}\n" \
	/* [Doruk-Aksoy] Whether a layer is bound, through the material array or bound with the material. */ \
	"bool fuaHasLayer(int layer) {\n" \
	"#ifdef FUA_BINDLESS\n" \
	"    return uSkyColor.w > 0.5 && fuaHeldSlot(fuaLayerSlot(layer)) > 0;\n" \
	"#elif defined(FUA_LAYER_BINDINGS)\n" \
	"    return fuaLayerSlot(layer) > 0;\n" \
	"#else\n" \
	"    return false;\n" \
	"#endif\n" \
	"}\n" \
	"vec4 fuaBrightTexel(vec2 uv) {\n" \
	"    vec2 bmUV = fuaFloodUV(uv);\n" \
	"#ifdef FUA_BINDLESS\n" \
	"    if (uSkyColor.w > 0.5 && vLightIndex > 0) return vBrightSlot > 0 ? texture(sampler2D(uMaterials[nonuniformEXT(vBrightSlot)], uMaterials_sampler), bmUV) : vec4(0.0);\n" \
	"#endif\n" \
	"    return texture(sampler2D(uBrightmap, uBrightmap_sampler), bmUV);\n" \
	"}\n" \
	FUA_NORMAL_MAP_GLSL("vPixelPos.xyz", "vUV") \
	"vec3 fuaUserLight(vec3 color);\n" \
	"#endif\n"

// [rc4l] The engine's real lighting, ported.
//
// This is a transcription of wadsrc/static/shaders/glsl/main.fp -- R_DoomLightingEquation and the
// getLightColor/applyFog pair -- not an approximation of it. Doom's light is not a multiply: it is a
// colormap *index* that darkens with distance, and the band structure that produces is most of what
// the game looks like. A flat multiply renders a world that is legible but visibly not Doom.
//
// The dist argument is gl_FragCoord.z exactly as the engine passes it, which is why the projection
// matrix had to be moved to Vulkan's [0,1] depth range first -- feeding a [-1,1] z into a 1/dist
// falloff would have produced light bands in the wrong places, and worse, plausible-looking ones.
//
// [rc4l] Ported here: software-mode light diminishing, fog-mode diminishing, coloured fog and both fog
// distance modes, with dynamic lights, brightmaps, desaturation, glowing walls and the fixed colormaps
// as separate uniforms and buffers elsewhere here.
//
// uCameraPos.w carries fua_dg_lightmode -- riding in the unused w of a vector already in the buffer
// makes the debug views free (no resize, no extra binding) so they can stay in the shipped shader.
// Two silent-failure bugs this port survived were caught only by looking at a picture; being able to
// ask the shader what it thinks depth and colour are is worth the three lines.
// [Doruk-Aksoy] The dynamic lights that reach this fragment, one at a time, each its position lp, colour lc (a 1 subtractive, plus 2 attenuated, plus 4 spot, plus 8 additive), offset d and falloff a, for the line after it to take; open, so that line ends with the loop's closing brace.
#define FUA_LIGHT_LOOP_GLSL \
	/* [rc4l] The fragment's light grid cell (tiles of kClusterTilesX by kClusterTilesY, kClusterSlices depth slices over uLightParams.zw, zero z meaning every light), which must light exactly as no grid does. */ \
	"    int first = 0;\n" \
	"    int count = n;\n" \
	/* [Doruk-Aksoy] A wide per-pixel model (marker 3) loops its own light list instead, the light buffer's words from vActorLight.y, vActorLight.z of them, held inside the buffer (ComputeWideModelLights). */ \
	"    bool listed = vActorLight.w > 2.5;\n" \
	"    if (listed) {\n" \
	"        first = max(int(vActorLight.y + 0.5), 0);\n" \
	"        count = clamp(int(vActorLight.z + 0.5), 0, max(int(LightBufferIn.lights.length()) * 4 - first, 0));\n" \
	"    }\n" \
	"    bool clustered = !listed && uLightParams.z > 0.0 && uLightParams.w > uLightParams.z;\n" \
	"    if (clustered) {\n" \
	"        int tileW = max((int(uScreen.x) + 31) / 32, 1);\n" \
	"        int tileH = max((int(uScreen.y) + 17) / 18, 1);\n" \
	"        int tx = clamp(int(gl_FragCoord.x) / tileW, 0, 31);\n" \
	"        int ty = clamp(int(gl_FragCoord.y) / tileH, 0, 17);\n" \
	/* [rc4l] Depth is the clip w the CPU slices lights by, from vPixelPos.w, since Firefox's WebGPU gives gl_FragCoord.w as w rather than 1/w and every fragment there read the nearest slice. */ \
	"        float depth = vPixelPos.w;\n" \
	"        int slice = 0;\n" \
	"        if (depth > uLightParams.z)\n" \
	"            slice = clamp(int(floor(log(depth / uLightParams.z) /\n" \
	"                log(uLightParams.w / uLightParams.z) * 24.0)), 0, 23);\n" \
	"        uvec2 cell = ClusterTableIn.clusterCells[(slice * 18 + ty) * 32 + tx];\n" \
	"        first = int(cell.x);\n" \
	"        count = int(cell.y);\n" \
	/* [rc4l] CLAMP the loop bound. It comes out of a buffer, and a buffer can be stale.\
	   Every light in the level is at most n, so anything larger is nonsense -- and nonsense is what\
	   the cluster grid holds around a level change, before the CPU rebuilds it for the new map. A\
	   garbage count runs this loop for millions of iterations, and a GPU loop that long IS a hang:\
	   Windows times it out, resets the device, and the driver terminates the process -- no\
	   exception, no dump, nothing in the log. See docs/tdr-crash-after-map-loads.md. One\
	   instruction makes a stale grid a wrong pixel for one frame instead of a dead process. */ \
	"        count = clamp(count, 0, n);\n" \
	"        first = max(first, 0);\n" \
	"    }\n" \
	"    for (int i = 0; i < count; i++) {\n" \
	/* ...and the index it reads: lights[] has n entries and a stale grid can name anything. An\
	   out-of-range read is undefined, not merely wrong. */ \
	"        int li = listed ? int(LightBufferIn.lights[(first + i) >> 2][(first + i) & 3] + 0.5)\n" \
	"               : clustered ? int(ClusterLightIndicesIn.clusterLights[first + i]) : i;\n" \
	"        li = clamp(li, 0, max(n - 1, 0));\n" \
	/* [rc4l] GL's flood stops at solid walls, so a light whose links do not name this surface does not light it. */ \
	"        if (vLinkId >= 0 && !fuaLightTouches(li, uint(vLinkId))) continue;\n" \
	/* [Doruk-Aksoy] A per-pixel model takes only the lights ShouldLightActor and its light link let reach it. */ \
	"        if (vActorLight.w > 1.5 && !fuaModelTakes(li)) continue;\n" \
	"        vec4 lp = LightBufferIn.lights[li*4];\n" \
	"        vec4 lc = LightBufferIn.lights[li*4+1];\n" \
	/* [Doruk-Aksoy] uzdoom@31fa78d7c9 hw_walls.cpp and hw_flats.cpp: a light whose kind has bit 16 (DONTLIGHTMAP) lights no wall or flat. */ \
	"        if (vLinkId >= 0 && (int(lc.a + 0.5) & 16) != 0) continue;\n" \
	"        vec3 d = lp.xyz - vPixelPos.xyz;\n" \
	/* The side test gl_GetLight does per surface: a light behind the plane does not light it.
	   Without this the backs of walls and the room next door get lit, which reads as a scene far
	   more saturated than GL's. */ \
	/* [rc4l] ...and the same test read off the plane instead of the fragment.

	   dot(n, lightPos) - planeD is dot(n, lightPos - fragPos) for any fragment ON the plane, so this
	   is the same quantity, computed from numbers that do not vary across the face. A light lying
	   exactly in the plane gives exactly zero and is KEPT, which is what gl_flats.cpp does: it drops
	   a light only when the plane is strictly on the wrong side of it. */ \
	/* [rc4l] ...and a light sitting exactly ON the plane is KEPT, which needs slack to survive.

	   gl_flats.cpp drops a light only when the plane is STRICTLY above it, so a light exactly in the
	   plane stays -- and Doom puts lights exactly in planes constantly. A projectile that dies on a
	   floor comes to rest ON it, so its z equals the plane there to the last bit of fixed point:
	   measured on dbab04 as a plasma ball at -59.053 under a floor plane of -59.053. GL keeps that
	   light. This test computes the same quantity in floats, from a normalised normal and a plane
	   constant built out of vertex coordinates in the thousands, so the exact zero arrives as a few
	   thousandths either side of it -- and on the wrong side an entire surface is culled at once.

	   That is what the reported hard cut-off was. Every plasma bolt landing on that floor lit the
	   walkway above and left the floor it was resting on completely black, along a dead straight line
	   at the piece boundary, in Vulkan only. GL 30.6 against Vulkan 0.0 over the same rectangle of
	   the same frozen frame.

	   The slack is a tenth of a map unit: thousands of times the float error being covered, and far
	   below anything a player could see -- a light a tenth of a unit behind a surface lights it now.
	   It is not an attempt to place the boundary exactly, which floats cannot do; it is to keep the
	   case Doom actually produces on the same side of it as GL. */ \
	/* [rc4l] ...and only while r_lights_checkside asks for it (uOptions.x), as gl_GetLight and the flats' test do. */ \
	"        if (uOptions.x > 0.5 && dot(vPlane.xyz, lp.xyz) - vPlane.w < -0.1) continue;\n" \
	"        float a = max(lp.w - length(d), 0.0) / lp.w;\n" \
	"        if (a <= 0.0) continue;\n"

// [Doruk-Aksoy] uzdoom@62afe5f0 main.fp and material_normal.fp: a spot (kind bit 4) lights only its cone, smoothstep from the outer cosine to the inner, and an attenuated light (bit 2) is taken by the cosine of the angle it arrives at against the normal N the caller lights by.
#define FUA_LIGHT_SHAPE_GLSL(N) \
	"        int kind = int(lc.a + 0.5);\n" \
	"        if ((kind & 4) != 0) {\n" \
	"            vec4 spot = LightBufferIn.lights[li*4+2];\n" \
	"            float cosOuter = LightBufferIn.lights[li*4+3].x;\n" \
	"            float cosDir = dot(normalize(d), spot.xyz);\n" \
	"            a *= spot.w > cosOuter ? smoothstep(cosOuter, spot.w, cosDir) : step(cosOuter, cosDir);\n" \
	"            if (a <= 0.0) continue;\n" \
	"        }\n" \
	/* [Doruk-Aksoy] uzdoom@62afe5f0 hw_GetDynModelLight adds every light to a model with forceAttenuate, so a per-pixel model takes each by its angle. */ \
	"        if ((kind & 2) != 0 || vActorLight.w > 1.5) {\n" \
	"            a *= clamp(dot(" N ", normalize(d)), 0.0, 1.0);\n" \
	"            if (a <= 0.0) continue;\n" \
	"        }\n" \
	"        bool subtractive = (kind & 1) != 0;\n" \
	"        bool additive = (kind & 8) != 0;\n"

// [rc4l] FUA_MAT_SLOTS, the material array's size, is defined by CompileShader from the device's limits (MaterialSlotCapacity).
#define FUA_LIGHT_GLSL \
	"#ifdef FUA_BINDLESS\n" \
	"#extension GL_EXT_nonuniform_qualifier : require\n" \
	"#endif\n" \
	"layout(location = 0) in vec2 vUV;\n" \
	"layout(location = 1) in vec3 vColor;\n" \
	"layout(location = 2) in vec3 vLightParm;\n" \
	"layout(location = 3) in vec4 vFog;\n" \
	"layout(location = 4) in vec4 vPixelPos;\n" \
	"layout(location = 5) flat in int vLightIndex;\n" \
	"layout(location = 6) in vec3 vNormal;\n" \
	"layout(location = 7) flat in vec4 vPlane;\n" \
	"layout(location = 8) flat in vec2 vWarp;\n" \
	"layout(location = 9) flat in vec4 vFloodU;\n" \
	"layout(location = 10) flat in vec4 vFloodV;\n" \
	"layout(location = 11) flat in vec4 vActorLight;\n" \
	"layout(location = 12) flat in int vBrightSlot;\n" \
	"layout(location = 13) flat in int vLinkId;\n" \
	"layout(location = 14) flat in float vPlain;\n" \
	"layout(location = 15) flat in float vDesaturation;\n" \
	"layout(location = 16) flat in float vHoleCut;\n" \
	"layout(location = 17) flat in float vTexFlags;\n" \
	"layout(location = 18) in vec3 vGlowDist;\n" \
	"layout(location = 19) flat in vec4 vGlowTop;\n" \
	"layout(location = 20) flat in vec4 vGlowBottom;\n" \
	"layout(location = 21) flat in vec4 vTint;\n" \
	"layout(location = 22) flat in vec3 vTintRange;\n" \
	FUA_DAMAGE_TINT_GLSL \
	/* [rc4l] GL's texture modes, as getTexel applies them: TM_MASK (texFlags 1) keeps only a stencil's shape, white, for its fill colour, and TM_INVERSE (16) inverts the colour, green and blue swapped as main.fp swaps them; then the damage tint getTexel mixes in. */ \
	"vec4 fuaTexMode(vec4 t) {\n" \
	"    int f = int(vTexFlags + 0.5);\n" \
	"    if ((f & 1) != 0) t = vec4(vec3(1.0), t.a);\n" \
	"    else if ((f & 16) != 0) t = vec4(1.0 - t.r, 1.0 - t.b, 1.0 - t.g, t.a);\n" \
	/* [Doruk-Aksoy] An empty slot is the one test it always was; a negative one holds a surface's UDMF colours (ComputeSurfaceColorTint). */ \
	"    if (vTint.a == 0.0) return t;\n" \
	"    if (vTint.a < 0.0) return fuaSurfaceColor(t, vTint, vTint.a < -1.5 ? vGlowDist.z : 0.0);\n" \
	"    return fuaDamageTint(t, vUV.t, vTint, vTintRange);\n" \
	"}\n" \
	/* [rc4l] ComputeDesaturate, line for line: main.fp's desaturate(), on the texel and the brightmap but never the light. */ \
	"vec3 fuaDesaturate(vec3 c) {\n" \
	"    if (vDesaturation <= 0.0) return c;\n" \
	"    float gray = c.r * 0.3 + c.g * 0.56 + c.b * 0.14;\n" \
	"    return mix(c, vec3(gray), vDesaturation);\n" \
	"}\n" \
	FUA_SCENE_CONSTANTS_GLSL \
	FUA_FIXED_COLORMAP_GLSL \
	FUA_FUZZ_GLSL \
	"layout(binding = 1) uniform texture2D uTex; uniform sampler uTex_sampler;\n" \
	/* [rc4l] The brightmap layer, present on EVERY material -- black where there is none.
	   The brightmap is added to the lit colour, so black is the identity, and that removes the
	   alternative: a per-batch flag, a branch here, and a second pipeline permutation. */ \
	"layout(binding = 5) uniform texture2D uBrightmap; uniform sampler uBrightmap_sampler;\n" \
	/* [rc4l] Every material in the level, reachable from one descriptor set.

	   uSkyColor.w carries the live slot count, so zero means "use the bound texture" and the whole
	   thing switches from one constant, with no second pipeline and no shader permutation. The index
	   is vLightIndex -- the vertex field that used to hold a dynamic light index and has been dead
	   since this shader started testing every light -- so bindless costs no vertex bytes.

	   nonuniformEXT is not decoration: neighbouring fragments in one quad can sit on different
	   surfaces with different slots, and without it the index is assumed uniform across the wave
	   and the whole quad samples whichever one won. */ \
	/* [rc4l] Only where the device has the array (FUA_BINDLESS); WebGPU has no texture arrays, so it draws with a binding per material. */ \
	"#ifdef FUA_BINDLESS\n" \
	"layout(binding = 8) uniform texture2D uMaterials[FUA_MAT_SLOTS]; uniform sampler uMaterials_sampler;\n" \
	"#endif\n" \
	/* [Doruk-Aksoy] Without the array a material's layers and row are bound with it instead (ComputeLayerBindingsGlsl, FUA_LAYER_BINDINGS). */ \
	FUA_LAYER_BINDINGS_MARKER \
	/* [rc4l] GL's func_warp1.fp and func_warp2.fp, line for line -- see warp_compute for the tested copy. */ \
	"vec2 fuaWarp(vec2 uv) {\n" \
	"    if (vWarp.x < 0.5 || vWarp.x > 2.5) return uv;\n" \
	"    const float twoPi = 6.28318530717958647692;\n" \
	"    float t = uFrame.x * vWarp.y;\n" \
	"    vec2 o;\n" \
	"    if (vWarp.x < 1.5) {\n" \
	"        o.y = sin(twoPi * (uv.x + t * 0.125)) * 0.1;\n" \
	"        o.x = sin(twoPi * (uv.y + t * 0.125)) * 0.1;\n" \
	"    } else {\n" \
	"        float siny = sin(twoPi * (uv.y * 2.2 + t * 0.75)) * 0.03;\n" \
	"        o.y = siny + sin(twoPi * (uv.x * 0.75 + t * 0.75)) * 0.03;\n" \
	"        o.x = siny + sin(twoPi * (uv.x * 1.1 + t * 0.45)) * 0.02;\n" \
	"    }\n" \
	"    return uv + o;\n" \
	"}\n" \
	/* [rc4l] GL's flooded gap: where the eye's ray through this fragment meets the plane at vFloodU.w, w 1 when it does; flood_compute is the tested twin. */ \
	"vec4 fuaFloodPoint() {\n" \
	"    if (vFloodV.w < 0.5) return vec4(0.0);\n" \
	"    float rise = vPixelPos.y - uCameraPos.y;\n" \
	"    if (rise == 0.0) return vec4(0.0);\n" \
	"    float t = (vFloodU.w - uCameraPos.y) / rise;\n" \
	"    if (!(t > 0.0 && t <= 1.0)) return vec4(0.0);\n" \
	"    return vec4(uCameraPos.xyz + t * (vPixelPos.xyz - uCameraPos.xyz), 1.0);\n" \
	"}\n" \
	/* [rc4l] The plane's own texture coordinate there (mesh x and z are map x and y), or the wall's own when the eye is on the plane's far side. */ \
	"vec2 fuaFloodUV(vec2 uvIn) {\n" \
	"    vec4 q = fuaFloodPoint();\n" \
	"    if (q.w < 0.5) return uvIn;\n" \
	"    return vec2(dot(vFloodU.xy, q.xz) + vFloodU.z, dot(vFloodV.xy, q.xz) + vFloodV.z);\n" \
	"}\n" \
	"vec4 fuaTexel(vec2 uvIn) {\n" \
	"    vec2 uv = fuaWarp(fuaFloodUV(uvIn));\n" \
	"#ifdef FUA_BINDLESS\n" \
	"    if (uSkyColor.w > 0.5 && vLightIndex > 0)\n" \
	"        return texture(sampler2D(uMaterials[nonuniformEXT(vLightIndex)], uMaterials_sampler), uv);\n" \
	"#endif\n" \
	"    return texture(sampler2D(uTex, uTex_sampler), uv);\n" \
	"}\n" \
	/* [Doruk-Aksoy] Never taken (the slot count is never negative), but it keeps every layer binding in every stage, so a GLDEFS pipeline takes the plain one's bindings; first in each main, as in fuaTexel a GLDEFS shader's every getTexel copied its fifteen samples and cost GL's and FXC's compiles a quarter more. */ \
	"#ifdef FUA_LAYER_BINDINGS\n" \
	"#define FUA_LAYER_KEEP if (uSkyColor.w < -0.5) { outColor = fuaLayerKeep(vUV); return; }\n" \
	"#else\n" \
	"#define FUA_LAYER_KEEP\n" \
	"#endif\n" \
	FUA_MATERIAL_GLSL \
	"layout(std430, binding = 2) readonly buffer LightBuffer { vec4 lights[]; } LightBufferIn;\n" \
	/* [rc4l] ComputeBehindSkyHole, line for line: whether the eye's line to this fragment passes through one of the player's sky holes (two vec4s each, ComputeSkyHoleRecord) first. */ \
	"layout(std430, binding = 14) readonly buffer SkyHoles { vec4 skyHoles[]; } SkyHolesIn;\n" \
	/* [Doruk-Aksoy] After the holes, every fua_Material's uniform defaults then each actor's own values, kActorUniformVec4s vec4s a row (ComputeActorUniformRows). */ \
	"#ifdef FUA_USER_SHADER\n" \
	"vec4 fuaActorUniform(int i) {\n" \
	"    int row = int(vActorRow + 0.5) - 1;\n" \
	"    return row < 0 ? vec4(0.0) : SkyHolesIn.skyHoles[" FUA_ACTOR_ROWS_STR " + row * " FUA_ACTOR_UNIFORM_VEC4S_STR " + i];\n" \
	"}\n" \
	"#endif\n" \
	"bool fuaBehindSkyHole() {\n" \
	"    if (vHoleCut < 0.5) return false;\n" \
	"    vec2 d = vPixelPos.xz - uCameraPos.xz;\n" \
	"    int n = int(uFrame.z + 0.5);\n" \
	"    for (int i = 0; i < n; i++) {\n" \
	"        vec4 seg = SkyHolesIn.skyHoles[2 * i], zs = SkyHolesIn.skyHoles[2 * i + 1];\n" \
	"        vec2 e = seg.zw - seg.xy;\n" \
	"        float den = d.x * e.y - d.y * e.x;\n" \
	"        if (abs(den) < 1e-6) continue;\n" \
	"        vec2 w = seg.xy - uCameraPos.xz;\n" \
	"        float t = (w.x * e.y - w.y * e.x) / den;\n" \
	"        float s = (w.x * d.y - w.y * d.x) / den;\n" \
	"        if (s < 0.0 || s > 1.0 || t <= 0.0 || t >= 0.9999) continue;\n" \
	"        float h = uCameraPos.y + t * (vPixelPos.y - uCameraPos.y);\n" \
	"        if (h >= zs.x + s * (zs.z - zs.x) && h <= zs.y + s * (zs.w - zs.y)) return true;\n" \
	"    }\n" \
	"    return false;\n" \
	"}\n" \
	/* [rc4l] The cluster grid: (offset, count) per cell, and the runs those point into. */ \
	"layout(std430, binding = 6) readonly buffer ClusterTable { uvec2 clusterCells[]; } ClusterTableIn;\n" \
	"layout(std430, binding = 7) readonly buffer ClusterLightIndices { uint clusterLights[]; } ClusterLightIndicesIn;\n" \
	/* [rc4l] ComputeLightTouches, line for line: a light lights only the ids GL linked it to, and a count of all ones lights everything. */ \
	"layout(std430, binding = 12) readonly buffer LightTouchRanges { uvec2 lightTouch[]; } LightTouchRangesIn;\n" \
	"layout(std430, binding = 13) readonly buffer LightTouchIds { uint touchIds[]; } LightTouchIdsIn;\n" \
	"bool fuaLightTouches(int li, uint id) {\n" \
	"    uvec2 r = LightTouchRangesIn.lightTouch[li];\n" \
	"    if (r.y == 0xFFFFFFFFu) return true;\n" \
	"    uint lo = r.x, hi = r.x + r.y;\n" \
	"    while (lo < hi) {\n" \
	"        uint mid = (lo + hi) >> 1;\n" \
	"        uint v = LightTouchIdsIn.touchIds[mid];\n" \
	"        if (v == id) return true;\n" \
	"        if (v < id) lo = mid + 1u; else hi = mid;\n" \
	"    }\n" \
	"    return false;\n" \
	"}\n" \
	/* [Doruk-Aksoy] ComputeModelTakesLight, line for line, with the light's carrier and actor flags from its fourth vector's y and z; then the model's light link (vActorLight.y, plus one), hw_GetDynModelLight's section list. */ \
	/* [Doruk-Aksoy] A wide model's list (marker 3) was gathered on the CPU with both tests already. */ \
	"bool fuaModelTakes(int li) {\n" \
	"    if (vActorLight.w > 2.5) return true;\n" \
	"    vec4 own = LightBufferIn.lights[li*4+3];\n" \
	"    int flags = int(own.z + 0.5);\n" \
	"    bool carriesIt = own.y > 0.5 && abs(own.y - vActorLight.x) < 0.5;\n" \
	"    if ((flags & 4) != 0) return false;\n" \
	"    if ((flags & 1) != 0 && carriesIt) return false;\n" \
	"    if ((flags & 2) != 0 && !carriesIt) return false;\n" \
	"    return vActorLight.y < 0.5 || fuaLightTouches(li, uint(vActorLight.y + 0.5) - 1u);\n" \
	"}\n" \
	/* [Doruk-Aksoy] The normal a fragment is lit by: a per-pixel model's own (main.vp's vWorldNormal), else its surface's plane. */ \
	"vec3 fuaLitNormal() {\n" \
	"    if (vActorLight.w > 1.5) return dot(vNormal, vNormal) > 0.0 ? normalize(vNormal) : vec3(0.0);\n" \
	"    return vPlane.xyz;\n" \
	"}\n" \
	"layout(location = 0) out vec4 outColor;\n" \
	/* [rc4l] Every light, tested per fragment -- no per-surface light list at all.

	   The engine builds a list of lights touching each surface and hands the shader an index into it.
	   That index is rebuilt EVERY FRAME, so it cannot live in a static mesh: baking it produced a
	   world where the dynamic lights simply never appeared, because every piece had recorded -1 on
	   the frame it was baked.

	   Rather than re-upload geometry per frame to fix the index, this drops the whole mechanism: the
	   buffer holds all active lights and the fragment shader tests each one. That machinery exists to
	   save GPU work, and the scale probe measured this GPU at 0.018 ms/frame for the entire visible
	   world -- roughly 0.1% utilisation -- so there is nothing to save. It is also the shape a
	   clustered forward renderer wants next.

	   Layout: four vec4s a light, (x, z, y, radius), (r, g, b, mode) with mode 1 subtractive, 2 attenuated, 4 spot and 8 additive, then a spot's (direction, cos inner) and (cos outer). Positions
	   use the same axis swap as the mesh vertices, so they compare directly against vPixelPos.xyz. */ \
	/* [Doruk-Aksoy] uzdoom@62afe5f0 material_normal.fp, as Zandronum 3.3's main.fp: additive lights (kind bit 8) are kept apart from the others and added after the texture, desaturated and held to 1, by fuaAddAfter. */ \
	"vec3 fuaAddLight = vec3(0.0);\n" \
	"bool fuaAddLit = false;\n" \
	"vec3 fuaAddAfter(vec3 frag) { return fuaAddLit ? clamp(frag + fuaDesaturate(fuaAddLight), 0.0, 1.0) : frag; }\n" \
	/* [Doruk-Aksoy] The dynamic lights are gathered once a fragment (fuaDynGather, from main) and only added at each fuaDynLight, since FXC inlines every call and one loop a call made Direct3D 11's GLDEFS programs compile 3 to 5 times over. */ \
	"vec3 fuaDynSum = vec3(0.0);\n" \
	"bool fuaDynHas = false;\n" \
	"vec3 fuaDynAdd = vec3(0.0);\n" \
	"bool fuaDynAddLit = false;\n" \
	"vec3 fuaDynLight(vec3 base) {\n" \
	"    fuaAddLight = fuaDynAdd;\n" \
	"    fuaAddLit = fuaDynAddLit;\n" \
	"    return fuaDynHas ? clamp(base + fuaDynSum, 0.0, 1.4) : base;\n" \
	"}\n" \
	"void fuaDynGather() {\n" \
	"    int n = int(uLightParams.x);\n" \
	"    if (n <= 0) return;\n" \
	/* [rc4l] A zero normal means the CPU already did this piece's dynamic lighting -- take none here.

	   Sprites carry no normal, because a billboard turns to face the camera and has no side for a
	   light to be in front of or behind. That much was already true; what it also means is that a
	   sprite's dynamic light does not come from this loop at all. gl_SetDynSpriteLight computes it
	   on the CPU and the sprite derivation carries the result with the vertex colour, so adding the lights
	   again here counts them twice AND ignores everything that function knows.

	   DONTLIGHTSELF is what makes that visible. An item does not light itself: gl_SetDynSpriteLight
	   skips a light whose target is the actor being lit, so Freedoom MAP01's armor bonus is supposed
	   to sit DARK in the green pool its own glow throws on the floor. GL draws it that way. This loop
	   knows nothing of owners, lit it with its own light, and the sprite came out green: 48.7 against
	   GL's 15.4 in the green channel, with the floor beneath it agreeing in both.

	   So the marker now carries its full meaning -- no side, and no light from here. */ \
	"    if (vActorLight.w < 1.5 && dot(vPlane.xyz, vPlane.xyz) <= 0.0001) return;\n" \
	"    vec3 dyn = vec3(0.0);\n" \
	"    vec3 litN = fuaLitNormal();\n" \
	FUA_LIGHT_LOOP_GLSL \
	FUA_LIGHT_SHAPE_GLSL("litN") \
	"        if (additive) { fuaDynAdd += lc.rgb * a; fuaDynAddLit = true; }\n" \
	"        else if (subtractive) dyn -= lc.rgb * a;\n" \
	"        else            dyn += lc.rgb * a;\n" \
	"    }\n" \
	"    fuaDynSum = dyn;\n" \
	"    fuaDynHas = true;\n" \
	"}\n" \
	/* [Doruk-Aksoy] A GLDEFS program gathers before its texel, which Process(color)'s light already takes; a plain one after its discard, so a dropped texel runs no loop. */ \
	"#ifdef FUA_USER_SHADER\n" \
	"#define FUA_GATHER_EARLY fuaDynGather();\n" \
	"#define FUA_GATHER_LATE\n" \
	"#else\n" \
	"#define FUA_GATHER_EARLY\n" \
	"#define FUA_GATHER_LATE fuaDynGather();\n" \
	"#endif\n" \
	FUA_SECTOR_LIGHT_GLSL \
	/* [Doruk-Aksoy] features/view-fog, last on every world fragment by its piece's style; the weapon and anything else on the HUD (texFlags 4) never. */ \
	"vec4 fuaSceneFog(vec4 c) {\n" \
	"    int flags = int(vTexFlags + 0.5);\n" \
	"    return (flags & 4) != 0 ? c : fuaViewFogStyled(c, vPixelPos.xyz, fuaFogStyleOf(flags));\n" \
	"}\n" \
	"vec3 fuaShadeEx(vec3 texel, bool wantDynLight) {\n" \
	"    vec3 undesaturated = texel;\n" \
	"    texel = fuaDesaturate(texel);\n" \
	"    float dbg = uCameraPos.w;\n" \
	"    if (dbg == 2.0) return vec3(gl_FragCoord.z);\n" \
	"    if (dbg == 3.0) return vec3(fract(gl_FragCoord.z * 64.0));\n" \
	"    if (dbg == 4.0) return vColor;\n" \
	"    if (dbg == 10.0) return texel;\n" \
	"    if (dbg == 11.0) return fuaDynLight(vec3(0.0));\n" \
	"    if (dbg == 12.0) return vec3(uLightParams.x / 16.0);\n" \
	"    if (dbg == 13.0) return vec3(LightBufferIn.lights[0].w / 256.0);\n" \
	/* [rc4l] 14: the surface NORMAL, 15: whether the interpolated world height holds still.

	   fuaDynLight decides whether a light reaches a surface with a SIGN TEST on the interpolated
	   world position, and a sign test is only as trustworthy as its inputs. On a floor the world
	   height is the same number at every fragment, so 15 has to come out flat black. Anything else
	   is the rasteriser handing back a height that wobbles -- and a light sitting AT that height
	   then switches on and off from fragment to fragment as the wobble crosses it. */ \
	"    if (dbg == 14.0) return vNormal * 0.5 + 0.5;\n" \
	"    if (dbg == 15.0) return vec3(fract(vPixelPos.y * 64.0));\n" \
	/* [rc4l] 16: the MATERIAL SLOT the fragment is using, as a grey ramp; 17: whether it is
	   taking the array at all. A surface that comes out white with bindless on looks the same
	   whether the slot is zero, the array is empty, or the switch is off, and these separate the
	   three without reading it off a guess. */ \
	"    if (dbg == 16.0) return vec3(float(vLightIndex) / 255.0);\n" \
	"    if (dbg == 17.0) return (uSkyColor.w > 0.5 && vLightIndex > 0) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);\n" \
	"    if (dbg == 0.0) return texel * vColor;\n" \
	FUA_SURFACE_AT_GLSL \
	"    if (dbg == 5.0) return vec3(fogfactor);\n" \
	"    if (dbg == 6.0) return vFog.rgb;\n" \
	"    if (dbg == 7.0) return vec3(clamp(vPixelPos.w / 2000.0, 0.0, 1.0));\n" \
	"    if (dbg == 8.0) return vec3(clamp(-vLightParm.y * 20000.0, 0.0, 1.0));\n" \
	"    if (dbg == 9.0) return vec3(fogMode > 0.0 ? 1.0 : 0.0, fogMode < 0.0 ? 1.0 : 0.0, 0.0);\n" \
	FUA_CLIP_SURFACE_GLSL \
	/* [rc4l] Under a fixed colormap main.fp takes no light, fog, desaturation or dynamic light, recolouring the texel in the piece's own colour: white for a level surface (texFlags 8), whose baked colour is its light, and a sprite's or decal's built under the colormap. */ \
	/* [rc4l] ...and a 3D fog layer's panel (texFlags 64) is not drawn at all, as GL's walls leave out an untextured one. */ \
	"    if (uFixedColormap.w > 0.5) {\n" \
	"        if ((int(vTexFlags + 0.5) & 64) != 0) discard;\n" \
	"        return fuaFixedColormap(undesaturated * ((int(vTexFlags + 0.5) & 8) != 0 ? vec3(1.0) : vColor));\n" \
	"    }\n" \
	FUA_SECTOR_LIGHT_UP_GLSL \
	FUA_BRIGHTMAP_LIGHT_GLSL \
	FUA_DYN_LIGHT_UP_GLSL \
	"    vec3 frag = fuaAddAfter(texel * color);\n" \
	"    return fuaColouredFog(frag, vFog.rgb, fogMode, fogfactor);\n" \
	"}\n" \
	"vec3 fuaShade(vec3 texel) { return fuaShadeEx(texel, true); }\n" \
	/* [Doruk-Aksoy] Zandronum 3.3's Process(color) contract: the light it is handed, without a brightmap (white under a fixed colormap), with the fog it took kept for fuaShadeFinal, which only recolours or fogs what Process returned. */ \
	"vec2 fuaProcessFog;\n" \
	"vec3 fuaProcessLight() {\n" \
	"    bool wantDynLight = true;\n" \
	FUA_SURFACE_AT_GLSL \
	"    fuaProcessFog = vec2(fogMode, fogfactor);\n" \
	FUA_CLIP_SURFACE_GLSL \
	"    if (uFixedColormap.w > 0.5) {\n" \
	"        if ((int(vTexFlags + 0.5) & 64) != 0) discard;\n" \
	"        return vec3(1.0);\n" \
	"    }\n" \
	FUA_SECTOR_LIGHT_UP_GLSL \
	/* [Doruk-Aksoy] Zandronum 3.3's main.fp hands the light to the shader's ProcessLight before the dynamic lights. */ \
	"#ifdef FUA_USER_SHADER\n" \
	"    color = fuaUserLight(color);\n" \
	"#endif\n" \
	FUA_DYN_LIGHT_UP_GLSL \
	"    return color;\n" \
	"}\n" \
	"vec3 fuaShadeFinal(vec3 frag) {\n" \
	"    if (uFixedColormap.w > 0.5) return fuaFixedColormap(frag * ((int(vTexFlags + 0.5) & 8) != 0 ? vec3(1.0) : vColor));\n" \
	"    return fuaColouredFog(fuaAddAfter(frag), vFog.rgb, fuaProcessFog.x, fuaProcessFog.y);\n" \
	"}\n" \
	"#ifdef FUA_USER_SHADER\n" \
	/* [Doruk-Aksoy] uzdoom@62afe5f0a914610bd70ea9302da992ede38a36ad material_specular.fp: Blinn-Phong highlights over the dynamic lights, the light and the highlight each desaturated and held to 1.4, an actor's own light taken without one. */ \
	"vec3 fuaSpecularLit(Material m, vec3 texel, vec3 color, bool wantDynLight) {\n" \
	"    vec3 dyn = wantDynLight && vActorLight.w > 0.5 && vActorLight.w < 1.5 ? vActorLight.rgb : vec3(0.0);\n" \
	"    vec3 spec = vec3(0.0);\n" \
	"    vec3 add = vec3(0.0);\n" \
	"    bool addLit = false;\n" \
	"    int n = int(uLightParams.x);\n" \
	"    if (wantDynLight && (vActorLight.w <= 0.5 || vActorLight.w > 1.5) && n > 0 && (vActorLight.w > 1.5 || dot(vPlane.xyz, vPlane.xyz) > 0.0001)) {\n" \
	"    vec3 viewdir = normalize(uCameraPos.xyz - vPixelPos.xyz);\n" \
	FUA_LIGHT_LOOP_GLSL \
	FUA_LIGHT_SHAPE_GLSL("m.Normal") \
	"        if (additive) { add += lc.rgb * a; addLit = true; continue; }\n" \
	"        vec3 halfdir = normalize(viewdir + normalize(d));\n" \
	"        float s = a * m.SpecularLevel * pow(clamp(dot(halfdir, m.Normal), 0.0, 1.0), m.Glossiness * 4.0);\n" \
	"        float sgn = subtractive ? -1.0 : 1.0;\n" \
	"        dyn += sgn * lc.rgb * a;\n" \
	"        spec += sgn * lc.rgb * s;\n" \
	"    }\n" \
	"    }\n" \
	"    vec3 frag = texel * clamp(color + fuaDesaturate(dyn), 0.0, 1.4) + m.Specular * clamp(fuaDesaturate(spec), 0.0, 1.4);\n" \
	"    return addLit ? clamp(frag + fuaDesaturate(add), 0.0, 1.0) : frag;\n" \
	"}\n" \
	/* [Doruk-Aksoy] uzdoom@62afe5f0a914610bd70ea9302da992ede38a36ad material_pbr.fp: Cook-Torrance over the dynamic lights in linear light, the room's light taken as irradiance through Schlick's Fresnel and the ambient occlusion. */ \
	"const float FUA_PI = 3.14159265359;\n" \
	"float fuaGGX(vec3 N, vec3 H, float roughness) {\n" \
	"    float a2 = roughness * roughness * roughness * roughness;\n" \
	"    float NdotH = max(dot(N, H), 0.0);\n" \
	"    float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;\n" \
	"    return a2 / (FUA_PI * denom * denom);\n" \
	"}\n" \
	"float fuaSchlickGGX(float NdotV, float roughness) {\n" \
	"    float r = roughness + 1.0;\n" \
	"    float k = r * r / 8.0;\n" \
	"    return NdotV / (NdotV * (1.0 - k) + k);\n" \
	"}\n" \
	"vec3 fuaPBRLit(Material m, vec3 texel, vec3 ambientLight, bool wantDynLight) {\n" \
	"    vec3 albedo = pow(texel, vec3(2.2));\n" \
	"    vec3 N = m.Normal;\n" \
	"    vec3 V = normalize(uCameraPos.xyz - vPixelPos.xyz);\n" \
	"    vec3 F0 = mix(vec3(0.04), albedo, m.Metallic);\n" \
	"    vec3 Lo = wantDynLight && vActorLight.w > 0.5 && vActorLight.w < 1.5 ? vActorLight.rgb : vec3(0.0);\n" \
	"    int n = int(uLightParams.x);\n" \
	"    if (wantDynLight && (vActorLight.w <= 0.5 || vActorLight.w > 1.5) && n > 0 && (vActorLight.w > 1.5 || dot(vPlane.xyz, vPlane.xyz) > 0.0001)) {\n" \
	FUA_LIGHT_LOOP_GLSL \
	FUA_LIGHT_SHAPE_GLSL("N") \
	/* [Doruk-Aksoy] uzdoom@62afe5f0 material_pbr.fp loops over the modulated and subtractive lists only, so a PBR surface takes no additive light. */ \
	"        if (additive) continue;\n" \
	"        vec3 L = normalize(d);\n" \
	"        vec3 H = normalize(V + L);\n" \
	"        float G = fuaSchlickGGX(max(dot(N, V), 0.0), m.Roughness) * fuaSchlickGGX(max(dot(N, L), 0.0), m.Roughness);\n" \
	"        vec3 F = F0 + (1.0 - F0) * pow(1.0 - clamp(dot(H, V), 0.0, 1.0), 5.0);\n" \
	"        vec3 kD = (vec3(1.0) - F) * (1.0 - m.Metallic);\n" \
	"        vec3 specular = fuaGGX(N, H, m.Roughness) * G * F / max(4.0 * clamp(dot(N, V), 0.0, 1.0) * clamp(dot(N, L), 0.0, 1.0), 0.001);\n" \
	"        Lo += (subtractive ? -1.0 : 1.0) * (kD * albedo / FUA_PI + specular) * lc.rgb * a;\n" \
	"    }\n" \
	"    }\n" \
	"    vec3 F = F0 + (max(vec3(1.0 - m.Roughness), F0) - F0) * pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 5.0);\n" \
	"    vec3 ambient = (vec3(1.0) - F) * pow(ambientLight, vec3(2.2)) * albedo * m.AO;\n" \
	"    return pow(max(ambient + Lo, vec3(0.0)), vec3(1.0 / 2.2));\n" \
	"}\n" \
	/* [Doruk-Aksoy] UZDoom main.fp's getLightColor for a GLDEFS program's material: the sector light and glow, the material's glow mixed and bright added (not for an old ProcessMaterial), the shader's ProcessLight, the dynamic lights through its type's light model when its maps are bound, then fog. */ \
	"vec3 fuaShadeMaterial(Material m, int type, bool layered) {\n" \
	"    bool wantDynLight = true;\n" \
	"    vec3 undesaturated = m.Base.rgb;\n" \
	"    vec3 texel = fuaDesaturate(m.Base.rgb);\n" \
	FUA_SURFACE_AT_GLSL \
	FUA_CLIP_SURFACE_GLSL \
	"    if (uFixedColormap.w > 0.5) {\n" \
	"        if ((int(vTexFlags + 0.5) & 64) != 0) discard;\n" \
	"        return fuaFixedColormap(undesaturated * ((int(vTexFlags + 0.5) & 8) != 0 ? vec3(1.0) : vColor));\n" \
	"    }\n" \
	FUA_SECTOR_LIGHT_UP_GLSL \
	"    if (layered) {\n" \
	"        color = mix(color, fuaDesaturate(m.Glow.rgb), m.Glow.a);\n" \
	"        color = min(color + fuaDesaturate(m.Bright.rgb), vec3(1.0));\n" \
	"    }\n" \
	"    color = fuaUserLight(color);\n" \
	"    vec3 frag;\n" \
	"    if (type == 1 && fuaHasLayer(0)) frag = fuaSpecularLit(m, texel, color, wantDynLight);\n" \
	"    else if (type == 2 && fuaHasLayer(0)) frag = fuaPBRLit(m, texel, color, wantDynLight);\n" \
	"    else {\n" \
	FUA_DYN_LIGHT_UP_GLSL \
	"        frag = fuaAddAfter(texel * color);\n" \
	"    }\n" \
	"    return fuaColouredFog(frag, vFog.rgb, fogMode, fogfactor);\n" \
	"}\n" \
	"#endif\n" \
	/* [Doruk-Aksoy] The piece's texel through its GLDEFS shader in that shader's own program, the alpha it is drawn at, and its colour shaded as its shader's entry asks (ComputeUserProgramBlock); defined at FUA_PROGRAM_BLOCK. */ \
	"vec4 fuaSurfaceTexel(vec2 fuaUV);\n" \
	"float fuaSurfaceAlpha();\n" \
	"vec3 fuaSurfaceShade(vec4 t);\n" \
	/* [Doruk-Aksoy] Set where a piece shades as a plain texel whatever its program, so fuaSurfaceShade holds the one fuaShade FXC inlines. */ \
	"bool fuaPlainShade = false;\n"

// [Doruk-Aksoy] Every scene fragment shader ends here, where CompileShader puts fuaSurfaceTexel: plain, or one GLDEFS shader's program (features/hwshaders), last so its macros reach nothing of ours.
#define FUA_PROGRAM_BLOCK "//FUA_USER_SHADERS\n"

// [rc4l] Opaque: no discard, so early-Z survives and overdrawn fragments are never shaded.
static const char *kScenePSOpaque =
	"#version 450\n"
	FUA_LIGHT_GLSL
	"void main() {\n"
	"    FUA_LAYER_KEEP\n"
	"    FUA_GATHER_EARLY\n"
	"    vec4 t = fuaSurfaceTexel(vUV);\n"
	"    FUA_GATHER_LATE\n"
	"    outColor = fuaSceneFog(vec4(fuaSurfaceShade(t), 1.0));\n"
	"}\n"
	FUA_PROGRAM_BLOCK;

static const char *kScenePS =
	"#version 450\n"
	FUA_LIGHT_GLSL
	"void main() {\n"
	"    FUA_LAYER_KEEP\n"
	"    FUA_GATHER_EARLY\n"
	"    vec4 t = fuaSurfaceTexel(vUV);\n"
	/* [rc4l] GL's solid pass tests no alpha, so an upper, lower or one-sided middle shows its see-through texels in their own colour. */
	"    if (t.a < 0.5 && vPlain < 0.5) discard;\n"
	"    FUA_GATHER_LATE\n"
	"    outColor = fuaSceneFog(vec4(fuaSurfaceShade(t), 1.0));\n"
	"}\n"
	FUA_PROGRAM_BLOCK;

// [rc4l] Translucent: no alpha test, and the texture's own alpha multiplied by the piece's. The
// blend factors live in the pipeline, not here, so this one shader serves both the normal and the
// additive pass -- additive differs only in its destination factor.
// [rc4l] The world pass, writing its SURFACE NORMAL out alongside the colour.
//
// This is what makes a projected decal legitimate. A decal reads the depth buffer to find where a
// surface is, and it needs to know which way that surface faces to lay a picture into it. Without a
// normal to read it has to estimate one from neighbouring depth samples, and that estimate is wrong
// in all the places that matter: across a silhouette it straddles two unrelated surfaces, on a
// two-pixel sliver like the front of a low ledge there is no neighbourhood to sample, and at a
// grazing angle it is a difference of nearly-equal large numbers. Every decal artifact reported today
// traces back to that estimate -- a notch cut through a ledge, a mark that changed as the camera
// moved, a scorch smeared into radial streaks.
//
// The estimate was never necessary. This shader has the exact normal already: it arrives per vertex
// from the mesh, correct for walls, flats, slopes and both faces of a 3D floor. Writing it to a
// second target costs one attachment and deletes an entire class of bug.
//
// It also handles moving geometry for free, which the alternative does not: a door's normal is
// written fresh every frame from where the door actually is.
static const char *kScenePSGBuffer =
	"#version 450\n"
	FUA_LIGHT_GLSL
	"layout(location = 1) out vec4 outNormal;\n"
	"void main() {\n"
	"    FUA_LAYER_KEEP\n"
	"    FUA_GATHER_EARLY\n"
	"    vec4 t = fuaSurfaceTexel(vUV);\n"
	/* [rc4l] GL's solid pass tests no alpha, so an upper, lower or one-sided middle shows its see-through texels in their own colour. */
	"    if (t.a < 0.5 && vPlain < 0.5) discard;\n"
	"    FUA_GATHER_LATE\n"
	"    outColor = fuaSceneFog(vec4(fuaSurfaceShade(t), 1.0));\n"
	/* Encoded to 0..1 because the target is 8-bit unorm. That is coarse for lighting and ample here:
	   the decal pass uses this to lay axes into a plane and to ask how far a surface is from the
	   impact, and neither needs better than a degree or so. */
	/* [rc4l] Alpha says what the decal pass may paint: 1 a surface that takes marks, 0.75 one features/decals refuses (texFlags 16384), 0 nothing drawn. */
	"    outNormal = vec4(normalize(vNormal) * 0.5 + 0.5, (int(vTexFlags + 0.5) & 16384) != 0 ? 0.75 : 1.0);\n"
	"}\n"
	FUA_PROGRAM_BLOCK;

static const char *kScenePSTrans =
	"#version 450\n"
	FUA_LIGHT_GLSL
	/* [Doruk-Aksoy] Under FUA_PREMUL (fua_dg_premulblend) the colour leaves multiplied by its alpha, with alpha 0 for an additive piece, whose screen the premultiplied blend then keeps whole; else as it is. */
	"#ifdef FUA_PREMUL\n"
	"vec4 fuaBlendOut(vec4 c) { return vec4(c.rgb * c.a, (int(vTexFlags + 0.5) & 32768) != 0 ? 0.0 : c.a); }\n"
	"#else\n"
	"vec4 fuaBlendOut(vec4 c) { return c; }\n"
	"#endif\n"
	"void main() {\n"
	"    FUA_LAYER_KEEP\n"
	"    FUA_GATHER_EARLY\n"
	/* [rc4l] A fog boundary sheet (texFlags 1024) is fogboundary.fp: its fog's colour at the fog's opacity there, none with fog off or under a fixed colormap, as gl_CheckFog and RenderFogBoundary decide. */
	"    if ((int(vTexFlags + 0.5) & 1024) != 0) {\n"
	"        if (uFixedColormap.w > 0.5 || vFog.a == 0.0) discard;\n"
	FUA_MIRROR_CLIP_GLSL("vPixelPos.xyz")
	"        outColor = fuaBlendOut(fuaSceneFog(vec4(vFog.rgb, 1.0 - fuaFogFactor(vFog.a, vLightParm.y, vPixelPos, uCameraPos.xyz))));\n"
	"        return;\n"
	"    }\n"
	/* [rc4l] A fuzzy sprite under r_fuzztype takes GL's fuzz shader (texFlags / 128), the jagged one sampling a splat of its coordinate. */
	/* [Doruk-Aksoy] ...through the program's one fuaSurfaceTexel, as a plain texel (fuaPlainShade), so FXC inlines a GLDEFS shader once. */
	"    bool fogLayer = (int(vTexFlags + 0.5) & 8192) != 0;\n"
	"    int fuzz = (int(vTexFlags + 0.5) >> 7) & 7;\n"
	"    fuaPlainShade = fuzz == 5 && !fogLayer;\n"
	"    vec4 t = fuaSurfaceTexel(fuaPlainShade ? fuaFuzzSplat(vUV, uFrame.x) : vUV);\n"
	/* [rc4l] GL's CM_FOGLAYER pass over a subtract sprite in coloured fog (texFlags 8192): the fog's colour at its opacity there, 0.75 of the texel's and the piece's alpha. */
	"    if (fogLayer) {\n"
	"        if (t.a <= 0.0 || fuaBehindSkyHole()) discard;\n"
	FUA_MIRROR_CLIP_GLSL("vPixelPos.xyz")
	"        outColor = fuaBlendOut(fuaSceneFog(vec4(vFog.rgb, (1.0 - fuaFogFactor(vFog.a, vLightParm.y, vPixelPos, uCameraPos.xyz)) * t.a * 0.75 * fuaSurfaceAlpha())));\n"
	"        return;\n"
	"    }\n"
	"    if (fuzz > 0) t = fuaFuzz(fuzz, vUV, uFrame.x, t);\n"
	/* [rc4l] An alpha-tested sprite drops what GL's uAlphaThreshold drops (uFrame.w); anything else only what is all but invisible. */
	"    if ((int(vTexFlags + 0.5) & 2) != 0 ? t.a <= uFrame.w : t.a < 0.04) discard;\n"
	"    FUA_GATHER_LATE\n"
	/* [Doruk-Aksoy] The jagged fuzz's splat never ran the shader, so it is shaded as a plain texel (fuaPlainShade). */
	"    vec3 c = fuaSurfaceShade(t);\n"
	/* [rc4l] A sprite blended by its own colour (texFlags 32) is GL's GL_SRC_COLOR onto one, colour squared onto the screen, which the additive pipeline draws at alpha 1. */
	"    outColor = fuaBlendOut(fuaSceneFog((int(vTexFlags + 0.5) & 32) != 0 ? vec4(c * c, 1.0) : vec4(c, t.a * fuaSurfaceAlpha())));\n"
	"}\n"
	FUA_PROGRAM_BLOCK;

// [rc4l] The texture is an ALPHA MASK: its red channel is the shape, the colour is the vertex light.
//
// Shaded decals -- scorch marks, most bullet impacts -- store their silhouette in red and carry
// their colour on the decal itself, which RegisterDecal has already folded into the vertex light.
// Sampling one as an ordinary image reads the red channel as brightness and paints a white blob
// where GL paints a black burn. GL reaches the same result with TM_REDTOALPHA plus an object colour.
static const char *kScenePSRedAlpha =
	"#version 450\n"
	FUA_LIGHT_GLSL
	"void main() {\n"
	"    FUA_LAYER_KEEP\n"
	"    float a = fuaTexel(vUV).r * vLightParm.z;\n"
	"    if (a <= 0.0) discard;\n"
	/* [Doruk-Aksoy] Gathered only for the debug view of the dynamic lights (uCameraPos.w 11), since a decal takes none. */
	"    if (uCameraPos.w == 11.0) fuaDynGather();\n"
	// No dynamic lights: see fuaShadeEx. A scorch mark is black, so its vertex colour is zero, and
	// the dynamic light term would be the only thing left in it -- every burn mark in the room lit
	// up with the muzzle flash's colour when the weapon fired.
	"    outColor = fuaSceneFog(vec4(fuaShadeEx(vec3(1.0), false), a));\n"
	"}\n"
	FUA_PROGRAM_BLOCK;

#endif // ZX_DGSCENE_GLSL_H
