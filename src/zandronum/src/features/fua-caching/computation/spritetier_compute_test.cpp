// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "spritetier_compute.h"

#include <gtest/gtest.h>

using namespace zx::caching;

// [Doruk-Aksoy] A sprite keeps the nearer tier it is marked with, and an unmarked one takes the first.
TEST(SpriteTier, ASpriteKeepsItsNearerTier)
{
	EXPECT_EQ(kTierPlaced, ComputeMergeTier(0, kTierPlaced));
	EXPECT_EQ(kTierReached, ComputeMergeTier(0, kTierReached));
	EXPECT_EQ(kTierPlaced, ComputeMergeTier(kTierReached, kTierPlaced));
	EXPECT_EQ(kTierPlaced, ComputeMergeTier(kTierPlaced, kTierReached));
	EXPECT_EQ(kTierReached, ComputeMergeTier(kTierReached, 0));
}

// [Doruk-Aksoy] A placed actor's sprite frame drops the reach bit another frame gave, and a reached one never adds it to a placed sprite.
TEST(SpriteTier, APlacedSpriteFrameWinsOverAReachedOne)
{
	EXPECT_EQ(kHitSprite, ComputeSpriteHit(0, kTierPlaced));
	EXPECT_EQ(kHitSprite | kHitReach, ComputeSpriteHit(0, kTierReached));
	EXPECT_EQ(kHitSprite | kHitReach, ComputeSpriteHit(kHitSprite | kHitReach, kTierReached));
	EXPECT_EQ(kHitSprite, ComputeSpriteHit(kHitSprite | kHitReach, kTierPlaced));
	EXPECT_EQ(kHitSprite, ComputeSpriteHit(kHitSprite, kTierReached));
}

// [Doruk-Aksoy] Marks merge as one, the reach bit kept only while no mark names a placed sprite, and world marks stay.
TEST(SpriteTier, MarksMergeKeepingReachOnlyWithoutAPlacedSprite)
{
	EXPECT_EQ(1 | kHitSprite | kHitReach, ComputeMergeHits(1, kHitSprite | kHitReach));
	EXPECT_EQ(2 | kHitSprite, ComputeMergeHits(2 | kHitSprite, kHitSprite | kHitReach));
	EXPECT_EQ(kHitSprite, ComputeMergeHits(kHitSprite | kHitReach, kHitSprite));
	EXPECT_EQ(3, ComputeMergeHits(1, 2));
	EXPECT_EQ(0, ComputeMergeHits(0, 0));
}

// [Doruk-Aksoy] The closure keeps what only the players hold held, and reaches anything else's classes as reached.
TEST(SpriteTier, WhatOnlyThePlayersHoldReachesStaysHeld)
{
	EXPECT_EQ(kTierHeld, ComputeReachedTier(kTierHeld));
	EXPECT_EQ(kTierReached, ComputeReachedTier(kTierReached));
	EXPECT_EQ(kTierReached, ComputeReachedTier(kTierPlaced));
	EXPECT_EQ(kTierReached, ComputeMergeTier(kTierHeld, kTierReached));
}

// [Doruk-Aksoy] A held sprite carries the held bit, which any nearer sprite mark replaces whichever side it comes from.
TEST(SpriteTier, AHeldSpriteGivesWayToAnyNearerFrame)
{
	EXPECT_EQ(kHitSprite | kHitHeld, ComputeSpriteHit(0, kTierHeld));
	EXPECT_EQ(kHitSprite | kHitReach, ComputeSpriteHit(kHitSprite | kHitHeld, kTierReached));
	EXPECT_EQ(kHitSprite | kHitReach, ComputeSpriteHit(kHitSprite | kHitReach, kTierHeld));
	EXPECT_EQ(kHitSprite, ComputeSpriteHit(kHitSprite | kHitHeld, kTierPlaced));
	EXPECT_EQ(kHitSprite, ComputeMergeHits(kHitSprite | kHitHeld, kHitSprite));
	EXPECT_EQ(1 | kHitSprite | kHitHeld, ComputeMergeHits(1, kHitSprite | kHitHeld));
}
