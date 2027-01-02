// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for mixcolormap_compute: which 3D floors need a colormap of their own.
#include <gtest/gtest.h>

#include "features/gamecopy/computation/mixcolormap_compute.h"

using namespace zx::gamecopy;

TEST(MixColormap, FogInEitherSectorMixes)
{
	EXPECT_FALSE(ComputeMixesColormaps(0, 0, false));
	EXPECT_TRUE(ComputeMixesColormaps(0x102030, 0, false));
	EXPECT_TRUE(ComputeMixesColormaps(0, 0x102030, false));
}

TEST(MixColormap, AFloorKeepingItsModelsNeverMixes)
{
	EXPECT_FALSE(ComputeMixesColormaps(0x102030, 0x405060, true));
}
