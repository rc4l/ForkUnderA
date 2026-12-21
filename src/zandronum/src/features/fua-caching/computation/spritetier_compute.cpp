// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "spritetier_compute.h"

namespace zx { namespace caching {

unsigned char ComputeMergeTier(unsigned char have, unsigned char tier)
{
	if (have == 0) return tier;
	if (tier == 0) return have;
	return tier < have ? tier : have;
}

unsigned char ComputeReachedTier(unsigned char from)
{
	return from == kTierHeld ? kTierHeld : kTierReached;
}

// [Doruk-Aksoy] The tier bits of a sprite mark, by rank: placed carries none, reached kHitReach, held kHitHeld.
static const unsigned char kTierBits[3] = { 0, kHitReach, kHitHeld };

// [Doruk-Aksoy] A sprite mark's rank in kTierBits.
static int SpriteRank(unsigned char marks)
{
	if ((marks & kHitHeld) != 0) return 2;
	return (marks & kHitReach) != 0 ? 1 : 0;
}

unsigned char ComputeMergeHits(unsigned char a, unsigned char b)
{
	const unsigned char merged = (unsigned char)((a | b) & ~(kHitReach | kHitHeld));
	int rank = 3;
	if ((a & kHitSprite) != 0) rank = SpriteRank(a);
	if ((b & kHitSprite) != 0 && SpriteRank(b) < rank) rank = SpriteRank(b);
	return rank == 3 ? merged : (unsigned char)(merged | kTierBits[rank]);
}

unsigned char ComputeSpriteHit(unsigned char have, unsigned char tier)
{
	const unsigned char bits = tier == kTierHeld ? kHitHeld : tier == kTierReached ? kHitReach : 0;
	return ComputeMergeHits(have, (unsigned char)(kHitSprite | bits));
}

}} // namespace zx::caching
