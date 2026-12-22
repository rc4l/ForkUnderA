//-----------------------------------------------------------------------------
//
// [ForkUnderA] cl_fua_caching -- level-load asset precache
//
// Modes: 0 = off (legacy lazy loading, byte-identical to stock behavior),
//        1 = every state of every placed actor class,
//        2 = mode 1 plus the transitive spawn closure (classes reachable
//            through constant DECORATE state parameters, drop items and
//            blood types), the default.
//
// Everything here is client/render/sound side only: it runs after
// P_SetupLevel has spawned things, is skipped on dedicated servers and
// during demo playback by its callers, and never touches sim state.
//
//-----------------------------------------------------------------------------

#ifndef __FUA_CACHING_H__
#define __FUA_CACHING_H__

#include "doomtype.h"

// The clamped cl_fua_caching value (0..2).
int FUA_CachingMode ();

// [Doruk-Aksoy] cl_fua_caching_budget: megabytes a level load makes ahead, 0 for the graphics card's share, -1 for every marked texture.
int FUA_CachingBudgetMb ();

// [Doruk-Aksoy] Marks every sprite of every class in the cached set with its nearer spritetier_compute tier (1 placed, 2 reached by the closure, 3 reached only from the players' inventory); called from DFrameBuffer::GetHitlist, no-op in mode 0.
void FUA_MarkCachedSprites (BYTE *spritelist, unsigned int numsprites);

// Marks property sounds and constant state-parameter sounds of the cached
// set as used. Called from S_PrecacheLevel before its cache/unload loops;
// no-op in mode 0.
void FUA_MarkCachedSounds ();

// [rc4l] Marks every frame of a marked texture's ANIMDEFS animation and a marked switch's other pictures with its marks, so neither is first loaded when it turns; no-op in mode 0.
void FUA_MarkAnimatedTextures (BYTE *hitlist);

// [rc4l] Where FUA_PrecacheDecals sends each template's graphic with the translation and shading its marks draw with, which a renderer making textures ahead installs.
typedef void (*FUA_DecalPrecacheFn) (const void *texture, int translation, bool redToAlpha);
void FUA_SetDecalPrecache (FUA_DecalPrecacheFn fn);

// [rc4l] Sends every DECALDEF template's graphic to the installed FUA_DecalPrecacheFn; no-op in mode 0 or with none installed.
void FUA_PrecacheDecals ();

// Drop the cached DECORATE constant-reference table. MUST be called when the actor
// classes are rebuilt (wad_reload restarts the engine): the table is keyed on and holds
// PClass pointers from the outgoing class set.
void FUA_CachingReset ();

#endif
