// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which sprites the precache makes first: those of the level's own actors, then those their spawn closure reaches, then those only the players' own inventory reaches.

#ifndef ZX_SPRITETIER_COMPUTE_H
#define ZX_SPRITETIER_COMPUTE_H

namespace zx { namespace caching {

// [Doruk-Aksoy] FTextureManager's sprite hit bit, and the ones a reached or a held sprite carries beside it.
const unsigned char kHitSprite = 8, kHitReach = 16, kHitHeld = 32;

// [Doruk-Aksoy] A sprite's tier: of a placed actor, MAPINFO's PrecacheClasses or a splash; reached by their spawn closure; or reached only from what the players hold.
const unsigned char kTierPlaced = 1, kTierReached = 2, kTierHeld = 3;

// [Doruk-Aksoy] The nearer of a sprite's tier so far (0 for none) and another it is marked with.
unsigned char ComputeMergeTier(unsigned char have, unsigned char tier);

// [Doruk-Aksoy] The tier of a class the closure reaches from a class of the given tier: held stays held, anything else is reached.
unsigned char ComputeReachedTier(unsigned char from);

// [Doruk-Aksoy] Two marks of one texture together, keeping the reach or held bit of the nearest tier any sprite mark among them has.
unsigned char ComputeMergeHits(unsigned char a, unsigned char b);

// [Doruk-Aksoy] A texture's marks once a sprite frame of the given tier shows it.
unsigned char ComputeSpriteHit(unsigned char have, unsigned char tier);

}} // namespace zx::caching

#endif // ZX_SPRITETIER_COMPUTE_H
