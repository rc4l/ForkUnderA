// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/mapinfo-auth/computation/mapinfoauth_compute.h"

using namespace zx::mapinfoauth;

TEST(MapInfoAuth, ComparesEveryIncludeButTheCorePk3s)
{
	EXPECT_FALSE(ComputeIncludeCompared(-1)) << "a lump that was not found";
	EXPECT_FALSE(ComputeIncludeCompared(0)) << "Doom 2 and its BFG edition include different core lumps, and join each other";
	EXPECT_TRUE(ComputeIncludeCompared(1)) << "an IWAD's own MAPINFO is compared, so what it includes is too";
	EXPECT_TRUE(ComputeIncludeCompared(5));
}

TEST(MapInfoAuth, ComparesEveryUMapInfoButTheIwads)
{
	EXPECT_FALSE(ComputeUMapInfoCompared(1, 1)) << "the re-released Heretic carries one and the original none";
	EXPECT_TRUE(ComputeUMapInfoCompared(0, 1));
	EXPECT_TRUE(ComputeUMapInfoCompared(2, 1));
}
