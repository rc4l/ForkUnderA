// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A model lit per pixel as uzdoom@62afe5f0 lights one: who is, which lights reach it, and the words its piece and each light carry for the shader to tell.
#ifndef ZX_MODELLIGHT_COMPUTE_H
#define ZX_MODELLIGHT_COMPUTE_H

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] uzdoom@62afe5f0 hw_sprites.cpp PutSprite: a model is lit per pixel unless it is a voxel, its MODELDEF says NoPerPixelLighting, it is drawn as a shadow, sprites take no dynamic light (r_light_sprites), it is fullbright or it is NODYNAMICLIGHTING; `enabled` is fua_mesh_modellights.
bool ComputeModelPerPixelLight(bool enabled, bool voxel, bool noPerPixelLighting, bool shadow, bool spritesTakeDynamicLight, bool fullbright, bool noDynamicLighting);

// [Doruk-Aksoy] UZDoom's gl_model_light_optimization_radius default: a model this wide or narrower takes only its own section's lights.
const float kModelLightOptimizationRadius = 16.f;

// [Doruk-Aksoy] AActor::RenderRadius, the larger of an actor's radius and its RenderRadius.
float ComputeActorRenderRadius(float radius, float renderRadius);

// [Doruk-Aksoy] hw_GetDynModelLight's choice as the light link a per-pixel model is lit through, plus one: its subsector's (lights linked there alone, as UZDoom's section dlist) when its render radius is within kModelLightOptimizationRadius, else 0 for every light that reaches it.
int ComputeModelLightLink(float renderRadius, int subsector);

// [Doruk-Aksoy] What a piece's actor light words (ScenePieceData's actorR, G, B and cpuLight) hold: a per-pixel model surface drawn from resident geometry its actor's index plus one, its light link plus one and 2, which the shader lights by; anything else the CPU's light and 1, or 0 for the shader's per-surface loop.
void ComputeActorLightWords(bool perPixel, bool gpuSurface, int actorIndex, int lightLink, const float cpuLight[3], bool usesCpuLight, float out[4]);

// [Doruk-Aksoy] A light's GLDEFS actor flags as the light buffer carries them: 1 dontlightself, 2 dontlightothers, 4 dontlightactors.
int ComputeLightActorFlags(bool dontLightSelf, bool dontLightOthers, bool dontLightActors);

// [Doruk-Aksoy] The scene shader's fuaModelTakes without its link test: whether a light of these flags, carried by actor index plus one `carrier` (0 for none), lights the per-pixel model of actor index plus one `actor`, as ShouldLightActor decides.
bool ComputeModelTakesLight(int flags, int carrier, int actor);

}} // namespace zx::levelmesh

#endif
