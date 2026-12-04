// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEPROPS_COMPUTE_H
#define ZX_DECORATEPROPS_COMPUTE_H

#include <cstdint>

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Which MBF21 group a DECORATE property names.
enum GroupKind
{
	kInfightingGroup,
	kProjectileGroup,
	kSplashGroup,
};

// [Doruk-Aksoy] The stored group for a DECORATE value, the value itself as in UZDoom (0 no group, -1 groupless for projectiles); false for a value UZDoom refuses.
bool ComputeDecorateGroupStored(GroupKind kind, int value, int *stored);

// [Doruk-Aksoy] How many tics a dead monster waits to respawn: MinRespawnTics when positive, its seconds when negative, else the skill's.
int ComputeRespawnTics(int skillRespawnTics, int minRespawnTics, int ticRate);

// [Doruk-Aksoy] An actor's damage to itself scaled by SelfDamageFactor and truncated, as UZDoom's, telefrag damage left whole.
int ComputeSelfDamage(int damage, double selfDamageFactor, bool telefrag);

// [Doruk-Aksoy] Whether DistanceCheck's CVar hides an actor this far from the view: at or past its value, never when it is negative (uzdoom@3f0ed5d252).
bool ComputeDistanceCheckHides(double dx, double dy, double dz, int check);

// [Doruk-Aksoy] UZDoom's RFF_ renderer features, which RenderRequired and RenderHidden name (constants.zs).
enum RenderFeature : uint32_t
{
	kRffFlatSprites = 1u << 0, kRffModels = 1u << 1, kRffSlope3DFloors = 1u << 2, kRffTiltPitch = 1u << 3, kRffRollSprites = 1u << 4,
	kRffUnclippedTex = 1u << 5, kRffMatShader = 1u << 6, kRffPostShader = 1u << 7, kRffBrightmap = 1u << 8, kRffColormap = 1u << 9,
	kRffPolygonal = 1u << 10, kRffTrueColor = 1u << 11, kRffVoxels = 1u << 12,
};
const int kRenderFeatureCount = 13;
// [Doruk-Aksoy] Each feature's name as UZDoom's r_showcaps prints it, by bit.
extern const char *const kRenderFeatureNames[kRenderFeatureCount];

// [Doruk-Aksoy] Our renderers' features: UZDoom's hardware set, truecolor always, voxels while they are drawn.
uint32_t ComputeRendererCaps(bool drawVoxels);

// [Doruk-Aksoy] Whether an actor goes undrawn: a feature it requires is missing (unless the filter is off) or one it hides from is there.
bool ComputeRenderFeatureHidden(uint32_t required, uint32_t hidden, uint32_t caps, bool filterOff);

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEPROPS_COMPUTE_H
