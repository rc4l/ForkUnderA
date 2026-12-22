// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/linereshape_compute.h"

#include <gtest/gtest.h>

using namespace zx::gamecopy;

namespace {
const LineWallLook kForcefield = { 100 * 65536 / 255, 80, 0x404 };
}

// [Doruk-Aksoy] ZDCMP2's forcefield faded by TranslucentLine kept the alpha the mesh first baked, since a line's change never rebaked its walls.
TEST(LineReshape, AnAlphaChangeRebakesTheWalls)
{
	LineWallLook faded = kForcefield;
	faded.alpha = 0;
	EXPECT_TRUE(ComputeLineReshapesWalls(kForcefield, faded));
}

TEST(LineReshape, ASpecialOrDrawFlagChangeRebakesTheWalls)
{
	LineWallLook cleared = kForcefield;
	cleared.special = 0;
	EXPECT_TRUE(ComputeLineReshapesWalls(kForcefield, cleared));
	LineWallLook plain = kForcefield;
	plain.drawFlags = 0x4;
	EXPECT_TRUE(ComputeLineReshapesWalls(kForcefield, plain));
}

TEST(LineReshape, AnUnchangedLookKeepsTheWalls)
{
	EXPECT_FALSE(ComputeLineReshapesWalls(kForcefield, kForcefield));
}
