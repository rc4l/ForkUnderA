// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/floorkind_compute.h"

#include <gtest/gtest.h>

#include "p_3dfloorflags.h"

using namespace zx::leveledit;

TEST(FloorKind, KnowsWhatScriptsMayAskFor)
{
	for (int kind : { 1, 2, 3, 1 | 4, 2 | 16 | 32 })
		EXPECT_TRUE(ComputeFloorKindKnown(kind)) << kind;
	// [Doruk-Aksoy] Vavoom's, the one that patches holes and the one that names a line are for maps alone.
	for (int kind : { 0, 4, 8 | 1, 64 | 1, -1 })
		EXPECT_FALSE(ComputeFloorKindKnown(kind)) << kind;
}

TEST(FloorKind, KindsAreSolidWaterOrNeither)
{
	const int drawn = FF_EXISTS | FF_RENDERALL, through = FF_SHOOTTHROUGH | FF_SEETHROUGH, inside = FF_ALLSIDES | FF_BOTHPLANES;
	EXPECT_EQ(ComputeFloorKind(0, 0, 255).flags, drawn);
	EXPECT_EQ(ComputeFloorKind(1, 0, 255).flags, drawn | FF_SOLID);
	EXPECT_EQ(ComputeFloorKind(2, 0, 255).flags, drawn | FF_SWIMMABLE | through | inside);
	EXPECT_EQ(ComputeFloorKind(3, 0, 255).flags, drawn | through);
	EXPECT_EQ(ComputeFloorKind(1 | 4, 0, 255).flags, drawn | FF_SOLID | inside);
	EXPECT_EQ(ComputeFloorKind(1 | 16 | 32, 0, 255).flags, drawn | FF_SOLID | through);
	EXPECT_EQ(ComputeFloorKind(3 | 16, 0, 255).flags, drawn | FF_SHOOTTHROUGH);
}

TEST(FloorKind, EachFlagAddsItsOwn)
{
	const int solid = ComputeFloorKind(1, 0, 255).flags;
	const struct { int flag, adds; } kinds[] = { { 1, FF_NOSHADE }, { 2, FF_DOUBLESHADOW }, { 4, FF_FOG }, { 8, FF_THINFLOOR }, { 16, FF_UPPERTEXTURE },
		{ 32, FF_LOWERTEXTURE }, { 64, FF_ADDITIVETRANS | FF_TRANSLUCENT }, { 128, 0 }, { 512, FF_FADEWALLS } };
	for (const auto &k : kinds)
		EXPECT_EQ(ComputeFloorKind(1, k.flag, 255).flags, solid | k.adds) << k.flag;
	EXPECT_EQ(ComputeFloorKind(3 | 16 | 32, 128, 255).flags, FF_EXISTS | FF_RENDERALL | FF_FLOOD | FF_SEETHROUGH | FF_SHOOTTHROUGH);
}

TEST(FloorKind, OpacityMakesItSeenThroughOrUnseen)
{
	EXPECT_EQ(ComputeFloorKind(1, 0, 128).flags, FF_EXISTS | FF_RENDERALL | FF_SOLID | FF_TRANSLUCENT);
	EXPECT_EQ(ComputeFloorKind(1, 0, 128).alpha, 128);
	EXPECT_EQ(ComputeFloorKind(1 | 4, 0, 0).flags, FF_EXISTS | FF_SOLID);
	EXPECT_EQ(ComputeFloorKind(1, 0, -5).alpha, 0);
	EXPECT_EQ(ComputeFloorKind(1, 0, 900).alpha, 255);
	EXPECT_EQ(ComputeFloorKind(1, 0, 900).flags, FF_EXISTS | FF_RENDERALL | FF_SOLID);
}
