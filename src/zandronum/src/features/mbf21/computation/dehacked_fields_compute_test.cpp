// [rc4l] Tests for the MBF21 DeHackEd field conversions, including end-to-end checks that the stored
// encoding feeds the damage-group predicates correctly. Encoding pinned to DSDA-Doom d_deh.c.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "gtest/gtest.h"

#include "features/mbf21/computation/dehacked_fields_compute.h"
#include "features/mbf21/computation/damage_groups_compute.h"

using namespace zx::mbf21;

static const int64_t FRACUNIT = 65536;

// ---- DSDHacked enable decision ---------------------------------------------

TEST(Mbf21DsdHacked, EnabledForPatchFormat6RegardlessOfDoomVersion)
{
	// Judgment's real header: Doom version 21, Patch format 6 -> must enable (this is the bug fix;
	// stock GZDoom gated on 2021 only and left Judgment's high frames out of range).
	EXPECT_TRUE(ComputeDsdHackedEnabled(21, 6));
	// Canonical MBF21 declaration.
	EXPECT_TRUE(ComputeDsdHackedEnabled(2021, 6));
	// A plain Boom/MBF format-6 patch also "enables" it, but harmlessly (it never references indices
	// past the static pools, so the lazy allocation never fires).
	EXPECT_TRUE(ComputeDsdHackedEnabled(19, 6));
}

TEST(Mbf21DsdHacked, EnabledForExplicit2021MarkerEvenIfFormatDiffers)
{
	EXPECT_TRUE(ComputeDsdHackedEnabled(2021, 5));
}

TEST(Mbf21DsdHacked, DisabledForOlderNonFormat6Patches)
{
	EXPECT_FALSE(ComputeDsdHackedEnabled(19, 5));   // vanilla-era
	EXPECT_FALSE(ComputeDsdHackedEnabled(21, 3));   // version 21 but not format 6 -> no extended nums
	EXPECT_FALSE(ComputeDsdHackedEnabled(0, 0));
}

// ---- group storage: [Doruk-Aksoy] as UZDoom stores it, 0 no group --------------

TEST(Mbf21DehFields, GroupsAreStoredAsWritten)
{
	EXPECT_EQ(ComputeDehGroupStored(0, false), IG_DEFAULT);   // DEH 0 is no group, as in UZDoom
	EXPECT_EQ(ComputeDehGroupStored(5, false), 5);
	EXPECT_EQ(ComputeDehGroupStored(0, true), PG_DEFAULT);
	EXPECT_EQ(ComputeDehGroupStored(3, true), 3);
}

TEST(Mbf21DehFields, NegativeProjectileGroupIsGroupless)
{
	EXPECT_EQ(ComputeDehGroupStored(-1, true), PG_GROUPLESS);
	EXPECT_EQ(ComputeDehGroupStored(-99, true), PG_GROUPLESS);
}

TEST(Mbf21DehFields, NegativeInfightingOrSplashGroupIsNoGroup)
{
	EXPECT_EQ(ComputeDehGroupStored(-1, false), SG_DEFAULT);
	EXPECT_EQ(ComputeDehGroupStored(-7, false), IG_DEFAULT);
}

// ---- melee range convention ------------------------------------------------

TEST(Mbf21DehFields, MeleeRangeDropsTwentyUnitRadius)
{
	// DEH 64.0 (the vanilla MELEERANGE) -> 44.0 in ZDoom's radius-excluding convention.
	EXPECT_EQ(ComputeMeleeRangeFixed(64 * FRACUNIT), 44 * FRACUNIT);
	EXPECT_EQ(ComputeMeleeRangeFixed(0), -20 * FRACUNIT);
	EXPECT_EQ(ComputeMeleeRangeFixed(100 * FRACUNIT), 80 * FRACUNIT);
}

// ---- end-to-end: stored groups drive the immunity predicates ---------------

TEST(Mbf21DehFields, GroupZeroGrantsNoImmunity)
{
	// [Doruk-Aksoy] Two things given DEH "Infighting group 0" still fight, group 0 being no group in UZDoom.
	const int g = ComputeDehGroupStored(0, false);
	EXPECT_FALSE(ComputeInfightingImmune(g, g));
	EXPECT_TRUE(ComputeInfightingImmune(ComputeDehGroupStored(2, false), ComputeDehGroupStored(2, false)));
}

TEST(Mbf21DehFields, StoredProjectileGroupSharedAcrossSpecies)
{
	const int g = ComputeDehGroupStored(4, true);
	EXPECT_TRUE(ComputeProjectileImmune(g, g, /*sameSpecies=*/false, /*sameActor=*/false));
}

TEST(Mbf21DehFields, GrouplessThingNotImmuneToOwnSpecies)
{
	const int g = ComputeDehGroupStored(-1, true);   // PG_GROUPLESS
	EXPECT_FALSE(ComputeProjectileImmune(g, g, /*sameSpecies=*/true, /*sameActor=*/false));
}

TEST(Mbf21DehFields, StoredSplashGroupBlocksChainExplosions)
{
	const int g = ComputeDehGroupStored(1, false);
	EXPECT_TRUE(ComputeSplashImmune(g, g));
}
