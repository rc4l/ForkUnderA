// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Sprites from game state: an actor's billboard derived here, as GLSprite::Process and Draw derive it, and handed to the backend's dynamic stream.

#ifndef ZX_SPRITEBUILD_H
#define ZX_SPRITEBUILD_H

#include "basictypes.h"          // [rc4l] fixed_t, which renderstyle.h uses without including
#include "r_data/renderstyle.h"   // [rc4l] FRenderStyle
#include "features/sprites/computation/spritestyle_compute.h"

struct FColormap;
struct particle_t;
struct sector_t;
struct subsector_t;

namespace zx { namespace levelmesh { struct MeshPiece; struct MeshVertex; } }
namespace zx { namespace gamecopy { struct ActorRecord; } }

namespace zx { namespace sprites {

// [rc4l] One drawn piece of a sprite: the quad's four corners and the record the backend shades it from.
struct SpritePiece;

// [rc4l] Derive an actor's sprite or model into the dynamic stream, noted for fua_sprite_check as well while it is on.
void BuildSprite(const zx::gamecopy::ActorRecord &thing);

// [rc4l] BuildSprite for `count` actors, in that order: sprites derived on the job pool and appended in turn, models and a sprite whose material is not made yet on the main thread; not for the checks, which compare one actor at a time.
void BuildSprites(const zx::gamecopy::ActorRecord *const *things, int count);

// [Doruk-Aksoy] The tic stream made from this frame's swept actors, those the shader draws as the CPU would for the whole tic.
void BuildTicSprites(const zx::gamecopy::ActorRecord *const *things, int count);
// [Doruk-Aksoy] Each frame, the swept actors whose tic piece still holds shown from it, every other one derived into the frame's stream as BuildSprites does.
void SplitFrameSprites(const zx::gamecopy::ActorRecord *const *things, int count);
// [Doruk-Aksoy] The last split's tic pieces shown and actors derived for the frame.
void LastTicSplit(int &shown, int &frameDerived);
// [Doruk-Aksoy] The last tic derive's actors left out, by reason: never drawn this tic, not drawn here, player or bob, model, shape, sector, actor shader, clip, glow, shadow or fog layer, lane, pieces.
void LastTicWhy(int out[12]);
// [Doruk-Aksoy] How many times the tic stream was made since the last call, which a test holds to the tics run.
unsigned TakeTicBuilds();

// [Doruk-Aksoy] A particle in `sector` (as GL's walk sees it) held for BuildQueuedParticles, in the order the walk reached it; what it reads of `sector` is taken now, as a fake flat dies with its subsector.
void QueueParticle(particle_t *particle, const void *who, sector_t *sector);

// [Doruk-Aksoy] The queued particles derived on the job pool from the view that queued them, then appended to the dynamic stream in queue order and noted for the check likewise.
void BuildQueuedParticles();

// [rc4l] With fua_sprite_check on, what GL drew for an actor or a particle, its `count` vertices with it, so the derivation can be compared against it.
void NoteGLSprite(const void *who, bool particle, const zx::levelmesh::MeshPiece &piece, const zx::levelmesh::MeshVertex *verts, int count);

// [rc4l] With the check on, a derived model's surface, held for the comparison instead of drawn.
void NoteDerivedSprite(const void *who, const zx::levelmesh::MeshPiece &piece, const zx::levelmesh::MeshVertex *verts, int count);

// [rc4l] Compare every actor GL drew this frame against the derivation; called once GL's sprites are in.
void CheckFrameSprites();


// [rc4l] An engine render style as spritestyle_compute takes it, and back.
SpriteStyle StyleOf(const FRenderStyle &s);
FRenderStyle RenderStyleOf(const SpriteStyle &s);
// [rc4l] The faces GL culls of a model drawn in an actor's style (ComputeModelCull), as the weapon or in the world.
int ActorModelCull(const FRenderStyle &style, bool hud, unsigned int modelFlags);
// [rc4l] The blend (MeshPiece::blendMode) an engine render style draws with at `alpha`.
int StyleBlendMode(const FRenderStyle &s, float alpha);

// [rc4l] GLSprite::Draw's translucent setup for a sprite or model piece of `style` at (x, y), under the colormap Draw has already touched, measured from the eye as GL measures a shadow.
// [Doruk-Aksoy] lightlevel is the light UZDoom gives GetFogDensity for a shadow.
SpriteDrawLook SpriteDrawLookAt(const SpriteStyle &style, float trans, const FColormap &cm, int lightlevel, float x, float y, bool model);


}} // namespace zx::sprites

#endif // ZX_SPRITEBUILD_H
