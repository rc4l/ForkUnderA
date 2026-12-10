// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "gtest/gtest.h"
#include "computation/psprite_links_compute.h"

// [rc4l] The weapon, an inactive flash, an overlay and three inactive targeter layers: script walks the weapon then the overlay.
TEST(PSpriteLinks, InactiveLayersAreSkipped)
{
	const bool active[] = { true, false, true, false, false, false };
	int next[6], head = 99;
	ComputePSpriteLinks(active, 6, next, &head);
	EXPECT_EQ(head, 0);
	EXPECT_EQ(next[0], 2);
	EXPECT_EQ(next[1], 2);
	EXPECT_EQ(next[2], -1);
	EXPECT_EQ(next[5], -1);
}

TEST(PSpriteLinks, NoActiveLayerLeavesNoHead)
{
	const bool active[] = { false, false };
	int next[2], head = 99;
	ComputePSpriteLinks(active, 2, next, &head);
	EXPECT_EQ(head, -1);
	EXPECT_EQ(next[0], -1);
	ComputePSpriteLinks(nullptr, 0, nullptr, &head);
	EXPECT_EQ(head, -1);
}

// [rc4l] A prediction's restore brings the weapon and a new overlay back over the weapon and an overlay that ended.
TEST(LayerReuse, AHeldLayerOfABroughtIdIsKeptAndTheRestRemoved)
{
	const int held[] = { 1, 5, 1000 };
	const int brought[] = { 1, 7, 1000 };
	int reuse[3];
	bool removes[3];
	ComputeLayerReuse(held, 3, brought, 3, reuse, removes);
	EXPECT_EQ(reuse[0], 0);
	EXPECT_EQ(reuse[1], -1);
	EXPECT_EQ(reuse[2], 2);
	EXPECT_FALSE(removes[0]);
	EXPECT_TRUE(removes[1]);
	EXPECT_FALSE(removes[2]);
}

TEST(LayerReuse, ARepeatedIdTakesEachHeldLayerOnce)
{
	const int held[] = { 3 };
	const int brought[] = { 3, 3 };
	int reuse[2];
	bool removes[1];
	ComputeLayerReuse(held, 1, brought, 2, reuse, removes);
	EXPECT_EQ(reuse[0], 0);
	EXPECT_EQ(reuse[1], -1);
	EXPECT_FALSE(removes[0]);
	ComputeLayerReuse(held, 1, nullptr, 0, reuse, removes);
	EXPECT_TRUE(removes[0]);
}
