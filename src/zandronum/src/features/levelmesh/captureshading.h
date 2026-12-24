// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The capture side's way into the light model: a surface's light and GL colormap, as GL's walk hands them over.

#ifndef ZX_CAPTURESHADING_H
#define ZX_CAPTURESHADING_H

#include "features/levelmesh/staticmesh.h"
#include "features/sprites/computation/spritestyle_compute.h"   // [rc4l] SpriteDrawLook
#include "features/udmf-keys/computation/udmfkeys_compute.h"   // [Doruk-Aksoy] SurfaceColors

// [rc4l] Global scope, since a forward declaration inside zx::levelmesh would name a different type from the engine's.
struct FColormap;
struct sector_t;

namespace zx { namespace levelmesh {

// [rc4l] Shade `out` as gl_SetColor and gl_SetFog would light this surface; `noFog` is the RENDERWALL_M2SNF case and `additive` fogs to black.
void CaptureShading(int lightlevel, int rellight, const FColormap &cm, MeshPiece &out,
                    bool noFog = false, bool additive = false);

// [Doruk-Aksoy] CaptureShading for a run of pieces under one shading environment, as one walk's wall decals are: the environment read once a run and the last piece's shading reused while its inputs match, since a band's decals share their light; StartShadingRun begins a run.
void StartShadingRun();
void CaptureRunShading(int lightlevel, int rellight, const FColormap &cm, MeshPiece &out);

// [rc4l] Shade a sprite or model piece as GLSprite::Draw does under `look`: fogged to black when additive and not at all under a fog layer, a shadow's fixed grey for its light, the actor's ThingColor over either, and the look's alpha.
// [Doruk-Aksoy] foglevel is the light its fog takes, Draw's foglevel (ComputeSpriteFogLevel), so a Bright sprite is still fogged as its room is.
void CaptureSpriteShading(int lightlevel, int foglevel, int rellight, const FColormap &cm, const zx::sprites::SpriteDrawLook &look,
                          unsigned thingColor, MeshPiece &out);

// [Doruk-Aksoy] features/udmf-keys: a surface's UDMF material colours into its tint slot (ComputeSurfaceColorTint), left empty when they change nothing; whether they were set.
bool CaptureSurfaceColors(const zx::udmfkeys::SurfaceColors &c, zx::damagetint::TintGradient &tint);

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9f6cd372a32ff5cf45ca6b55b24a73d HWSprite::DrawSprite's sector colours, color_sprites unless fullbright and coloradd_sprites, into an empty tint slot, so a damage tint keeps its own.
void CaptureSpriteColors(const sector_t *sec, bool fullbright, MeshPiece &out);

// [rc4l] Turn a copy of a fog-layer sprite's piece into GL's CM_FOGLAYER pass over it: fogged as gl_SetFog fogs it, drawn alpha-blended.
void CaptureFogLayer(int lightlevel, int foglevel, int rellight, const FColormap &cm, MeshPiece &out);

// [rc4l] A level surface's shading, as CaptureShading but with no fixed colormap: the cached mesh keeps its light through a power, and the shader applies the colormap over it, so a power starting, blinking or ending never re-bakes the level.
void CaptureLevelShading(int lightlevel, int rellight, const FColormap &cm, MeshPiece &out, bool noFog = false);

// [rc4l] CaptureLevelShading, and the surface lit from the sector light table thereafter when guess's sector gives back exactly the light and colormap it was shaded with (ComputeSectorLitReproduces); a guess of sector -1 shades as baked.
void CaptureLevelShadingFrom(int lightlevel, int rellight, const FColormap &cm, MeshPiece &out, bool noFog, const SectorLightRef &guess);

// [rc4l] Which shading of the level the bake is on, bumped by NoteLevelShadeChanged when a light setting changes, so a flat baked under the old ones is shaded again.
unsigned int LevelShadeGeneration();
void NoteLevelShadeChanged();

// [rc4l] Sector `sector`'s entry in the sector light table, from the render copy the bake reads.
SectorLightEntry SectorLightEntryOf(int sector);

// [rc4l] gl_SetColor's colour alone, as FillSimplePoly sets it for a textured automap floor: software lighting's curve swapped for the standard one.
void CapturePolyColor(int lightlevel, const FColormap &cm, float &r, float &g, float &b);


}} // namespace zx::levelmesh

#endif // ZX_CAPTURESHADING_H
