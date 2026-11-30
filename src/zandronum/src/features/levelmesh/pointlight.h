// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The dynamic light on a point or an actor as GL's gl_SetDynSpriteLight sums it, for sprites, particles and decals.

#ifndef ZX_POINTLIGHT_H
#define ZX_POINTLIGHT_H

#include "basictypes.h"   // [rc4l] fixed_t

struct subsector_t;
namespace zx { namespace gamecopy { struct ActorRecord; } }
namespace zx { namespace levelmesh { struct MeshPiece; } }

namespace zx { namespace levelmesh {

// [rc4l] The dynamic light at a point in a subsector, added to out, but not from a light self carries that does not light it.
// [Doruk-Aksoy] For an actor or particle (actor true), only from the lights UZDoom's ShouldLightActor lets light it.
void PointLight(fixed_t x, fixed_t y, fixed_t z, subsector_t *subsec, const void *self, bool actor, float out[3]);

// [rc4l] The dynamic light at an actor's middle, added to out.
void ActorLight(const zx::gamecopy::ActorRecord &self, float out[3]);

// [Doruk-Aksoy] A model piece of `self` lit per pixel when `perPixel` (ComputeModelPerPixelLight), through its record index and its light link (ComputeModelLightLink), as hw_GetDynModelLight gathers its lights.
void ModelPixelLight(const zx::gamecopy::ActorRecord &self, bool perPixel, MeshPiece &mp);

// [rc4l] The dynamic light at a point, from zero, and none without a subsector.
void PointDynamicLight(fixed_t x, fixed_t y, fixed_t z, subsector_t *subsec, float out[3]);

}} // namespace zx::levelmesh

#endif // ZX_POINTLIGHT_H
