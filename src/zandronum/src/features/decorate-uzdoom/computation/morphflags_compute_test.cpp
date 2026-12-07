// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/morphflags_compute.h"

using namespace zx::decorateuzdoom;

TEST(MorphFlags, InvulnerablePlayersMorphOnlyThemselvesUnderWhenInvulnerable)
{
	EXPECT_FALSE(ComputeMorphRefusedByInvuln(false, false, 0));
	EXPECT_TRUE(ComputeMorphRefusedByInvuln(true, false, 0));
	EXPECT_TRUE(ComputeMorphRefusedByInvuln(true, true, 0));
	EXPECT_TRUE(ComputeMorphRefusedByInvuln(true, false, kMorphWhenInvulnerable));
	EXPECT_FALSE(ComputeMorphRefusedByInvuln(true, true, kMorphWhenInvulnerable));
}

TEST(MorphFlags, IgnoreInvulnMorphsAnInvulnerablePlayerFromAnyone)
{
	EXPECT_FALSE(ComputeMorphRefusedByInvuln(true, false, kMorphIgnoreInvuln));
	EXPECT_FALSE(ComputeMorphRefusedByInvuln(true, true, kMorphIgnoreInvuln));
}

TEST(MorphFlags, InvulnerablePlayersUnmorphOnlyThemselvesByStyleOrStandardUndoing)
{
	EXPECT_FALSE(ComputeUnmorphRefusedByInvuln(false, false, 0, 0));
	EXPECT_TRUE(ComputeUnmorphRefusedByInvuln(true, false, kMorphWhenInvulnerable, kMorphStandardUndoing));
	EXPECT_TRUE(ComputeUnmorphRefusedByInvuln(true, true, 0, 0));
	EXPECT_FALSE(ComputeUnmorphRefusedByInvuln(true, true, kMorphWhenInvulnerable, 0));
	EXPECT_FALSE(ComputeUnmorphRefusedByInvuln(true, true, 0, kMorphUndoByTimeout));
	EXPECT_FALSE(ComputeUnmorphRefusedByInvuln(true, true, 0, kMorphUndoByChaosDevice));
}

TEST(MorphFlags, IgnoreInvulnUnmorphsAnInvulnerablePlayerFromAnyone)
{
	EXPECT_FALSE(ComputeUnmorphRefusedByInvuln(true, false, 0, kMorphIgnoreInvuln));
	// [Doruk-Aksoy] Only the unmorph's own flags count, not the style the morph was made with.
	EXPECT_TRUE(ComputeUnmorphRefusedByInvuln(true, false, kMorphIgnoreInvuln, 0));
}

TEST(MorphFlags, KeepArmorStopsTheArmorTaking)
{
	EXPECT_TRUE(ComputeMorphRemovesArmor(0));
	EXPECT_TRUE(ComputeMorphRemovesArmor(kMorphTransferTranslation));
	EXPECT_FALSE(ComputeMorphRemovesArmor(kMorphKeepArmor));
}

TEST(MorphFlags, TranslationPassesOnlyUnderTransferAndToATranslatableActor)
{
	EXPECT_FALSE(ComputeMorphTransfersTranslation(0, false));
	EXPECT_TRUE(ComputeMorphTransfersTranslation(kMorphTransferTranslation, false));
	EXPECT_FALSE(ComputeMorphTransfersTranslation(kMorphTransferTranslation, true));
}

TEST(MorphFlags, StandardUndoingIsTomeChaosAndTimeout)
{
	EXPECT_EQ(kMorphStandardUndoing, 0x100C);
}
