// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/autocompat/computation/autocompat_compute.h"

#include <gtest/gtest.h>

using namespace zx::autocompat;

namespace {
constexpr int kSecret = 0x0400;
}

TEST(AutocompatMissileClip, CompatFlagAloneClips)
{
	EXPECT_TRUE(ComputeMissileShouldClip(true, false, false, false));
}

TEST(AutocompatMissileClip, AutocompatClipsDoomFormatMapsInDoomOrChex)
{
	EXPECT_TRUE(ComputeMissileShouldClip(false, true, true, true));
}

TEST(AutocompatMissileClip, AutocompatLeavesOtherMapsAndGamesAlone)
{
	EXPECT_FALSE(ComputeMissileShouldClip(false, true, true, false));
	EXPECT_FALSE(ComputeMissileShouldClip(false, true, false, true));
}

TEST(AutocompatMissileClip, NeitherSettingNoClip)
{
	EXPECT_FALSE(ComputeMissileShouldClip(false, false, true, true));
}

TEST(AutocompatTransfersSecret, EitherSettingInDoom)
{
	EXPECT_TRUE(ComputeTransfersSecret(true, false, true));
	EXPECT_TRUE(ComputeTransfersSecret(false, true, true));
}

TEST(AutocompatTransfersSecret, NeverOutsideDoom)
{
	EXPECT_FALSE(ComputeTransfersSecret(true, true, false));
}

TEST(AutocompatTransfersSecret, NeitherSetting)
{
	EXPECT_FALSE(ComputeTransfersSecret(false, false, true));
}

TEST(AutocompatTransferredSpecial, ModelSecretCarriedWhenSecretsTransfer)
{
	EXPECT_EQ(kSecret | 7, ComputeTransferredSpecial(0, kSecret | 7, kSecret, true));
}

TEST(AutocompatTransferredSpecial, ModelSecretDroppedOtherwise)
{
	EXPECT_EQ(7, ComputeTransferredSpecial(0, kSecret | 7, kSecret, false));
}

TEST(AutocompatTransferredSpecial, TargetKeepsItsOwnSecretAndTakesTheModelsOtherBits)
{
	EXPECT_EQ(kSecret | 5, ComputeTransferredSpecial(kSecret | 9, 5, kSecret, false));
	EXPECT_EQ(kSecret | 5, ComputeTransferredSpecial(kSecret | 9, 5, kSecret, true));
}

TEST(AutocompatMikoportal, WrapsOnlyBelowVanillasLowestZWithTheFlag)
{
	EXPECT_TRUE(ComputeMikoportalWraps(kZUnderflow - 1, true));
	EXPECT_FALSE(ComputeMikoportalWraps(kZUnderflow, true));
	EXPECT_FALSE(ComputeMikoportalWraps(kZUnderflow - 1, false));
}
