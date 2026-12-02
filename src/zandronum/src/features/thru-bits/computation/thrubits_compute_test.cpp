// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Tests for UZDoom's ThruBits rules: which actors pass each other, and what a hitscan's or a rail's puff lets it pass.
#include "gtest/gtest.h"
#include "features/thru-bits/computation/thrubits_compute.h"

using namespace zx::thrubits;

namespace
{
const PuffThru kNone{ false, false, false, false, 0 };

// [Doruk-Aksoy] A shared bit passes when either side allows it, the mover or the other.
TEST(ComputeThruBitsPass, SharedBitAndEitherAllows)
{
	EXPECT_TRUE(ComputeThruBitsPass(1, kAllowThruBits, 1, 0));
	EXPECT_TRUE(ComputeThruBitsPass(1, 0, 1, kAllowThruBits));
	EXPECT_TRUE(ComputeThruBitsPass(1, kAllowThruBits, 1, kAllowThruBits));
	EXPECT_TRUE(ComputeThruBitsPass(0x80000001u, kAllowThruBits | 4, 0x80000000u, 0));
}

// [Doruk-Aksoy] Without ALLOWTHRUBITS on either side, shared bits do nothing, as in UZDoom.
TEST(ComputeThruBitsPass, NeitherAllowsBlocks)
{
	EXPECT_FALSE(ComputeThruBitsPass(1, 0, 1, 0));
	EXPECT_FALSE(ComputeThruBitsPass(~0u, ~kAllowThruBits, ~0u, ~kAllowThruBits));
}

// [Doruk-Aksoy] Bits that don't meet never pass, and an actor without bits passes nothing, whatever the other holds.
TEST(ComputeThruBitsPass, NoSharedBitBlocks)
{
	EXPECT_FALSE(ComputeThruBitsPass(1, kAllowThruBits, 2, kAllowThruBits));
	EXPECT_FALSE(ComputeThruBitsPass(0, kAllowThruBits, ~0u, kAllowThruBits));
	EXPECT_FALSE(ComputeThruBitsPass(~0u, kAllowThruBits, 0, kAllowThruBits));
}

// [Doruk-Aksoy] A puff without ALLOWTHRUFLAGS passes nothing by its own flags, as UZDoom keeps old mods' puffs as they were.
TEST(ComputePuffThru, NeedsAllowThruFlags)
{
	const PuffThru p = ComputePuffThru(kThruActors | kThruGhost, kThruSpecies, 0, kAllowThruBits, 7);
	EXPECT_FALSE(p.thruActors);
	EXPECT_FALSE(p.thruSpecies);
	EXPECT_FALSE(p.thruGhosts);
	EXPECT_FALSE(p.useThruBits);
	EXPECT_EQ(0u, p.thruBits);
}

// [Doruk-Aksoy] With ALLOWTHRUFLAGS each rule follows its own flag, and the bits are kept.
TEST(ComputePuffThru, EachRuleFromItsFlag)
{
	const PuffThru all = ComputePuffThru(kThruActors | kThruGhost, kThruSpecies, kAllowThruFlags, kAllowThruBits, 7);
	EXPECT_TRUE(all.thruActors);
	EXPECT_TRUE(all.thruSpecies);
	EXPECT_TRUE(all.thruGhosts);
	EXPECT_TRUE(all.useThruBits);
	EXPECT_EQ(7u, all.thruBits);
	const PuffThru none = ComputePuffThru(~(kThruActors | kThruGhost), ~kThruSpecies, kAllowThruFlags, ~kAllowThruBits, 7);
	EXPECT_FALSE(none.thruActors);
	EXPECT_FALSE(none.thruSpecies);
	EXPECT_FALSE(none.thruGhosts);
	EXPECT_FALSE(none.useThruBits);
}

// [Doruk-Aksoy] THRUACTORS passes every actor, ThruBits the ones sharing a bit, THRUGHOST ghosts, THRUSPECIES the puff's own species.
TEST(ComputePuffPasses, EachRule)
{
	const auto same = [] { return true; };
	const auto other = [] { return false; };
	EXPECT_TRUE(ComputePuffPasses(PuffThru{ true, false, false, false, 0 }, 0, false, other));
	EXPECT_TRUE(ComputePuffPasses(PuffThru{ false, false, false, true, 6 }, 2, false, other));
	EXPECT_FALSE(ComputePuffPasses(PuffThru{ false, false, false, true, 6 }, 1, false, other));
	EXPECT_FALSE(ComputePuffPasses(PuffThru{ false, false, false, false, 6 }, 2, false, other));
	EXPECT_TRUE(ComputePuffPasses(PuffThru{ false, false, true, false, 0 }, 0, true, other));
	EXPECT_FALSE(ComputePuffPasses(PuffThru{ false, false, true, false, 0 }, 0, false, other));
	EXPECT_FALSE(ComputePuffPasses(kNone, ~0u, true, same));
	EXPECT_TRUE(ComputePuffPasses(PuffThru{ false, true, false, false, 0 }, 0, false, same));
	EXPECT_FALSE(ComputePuffPasses(PuffThru{ false, true, false, false, 0 }, 0, false, other));
}

// [Doruk-Aksoy] The species, a name lookup, is asked only of a puff that passes its own species.
TEST(ComputePuffPasses, AsksSpeciesOnlyWhenItMatters)
{
	int asked = 0;
	const auto count = [&] { ++asked; return true; };
	EXPECT_FALSE(ComputePuffPasses(kNone, ~0u, true, count));
	EXPECT_TRUE(ComputePuffPasses(PuffThru{ true, true, false, false, 0 }, 0, false, count));
	EXPECT_EQ(0, asked);
	EXPECT_TRUE(ComputePuffPasses(PuffThru{ false, true, false, false, 0 }, 0, false, count));
	EXPECT_EQ(1, asked);
}
}
