// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehsound_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

TEST(DehSound, ATableSoundIsTheTables)
{
	EXPECT_EQ(ComputeDehSoundSlot(0, 109, 12, false, true), kDehSoundMapped);
	EXPECT_EQ(ComputeDehSoundSlot(108, 109, 40, true, false), kDehSoundMapped);
}

TEST(DehSound, ANegativeIndexIsNoSound)
{
	EXPECT_EQ(ComputeDehSoundSlot(-1, 109, 0, true, false), kDehSoundNone);
}

// [Doruk-Aksoy] A DSDHacked patch may name sound 600 before its [SOUNDS] block, so it gets a placeholder the block then gives a lump.
TEST(DehSound, PastTheTableADsdhackedPatchGetsAPlaceholder)
{
	EXPECT_EQ(ComputeDehSoundSlot(599, 109, 0, true, false), kDehSoundTentative);
	EXPECT_EQ(ComputeDehSoundSlot(599, 109, 0, false, false), kDehSoundNone);
	EXPECT_EQ(ComputeDehSoundSlot(599, 109, 0, true, true), kDehSoundNone);
}

TEST(DehSound, AnEmptyTableSlotIsAPlaceholderToo)
{
	EXPECT_EQ(ComputeDehSoundSlot(5, 109, 0, true, false), kDehSoundTentative);
	EXPECT_EQ(ComputeDehSoundSlot(5, 109, 0, false, false), kDehSoundNone);
}

TEST(DehSound, ThePlaceholderNameIsUZDooms)
{
	EXPECT_EQ(ComputeDehTentativeSoundName(599), "~dsdhacked/#599");
	EXPECT_EQ(ComputeDehTentativeSoundName(0), "~dsdhacked/#0");
}
